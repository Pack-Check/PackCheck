package com.hotel.packcheck.mqtt;

import com.hotel.packcheck.config.MqttConfig;
import com.hotel.packcheck.dto.CartWebSocketStatus;
import com.hotel.packcheck.entity.Cart;
import com.hotel.packcheck.entity.Hotel;
import com.hotel.packcheck.enums.CartMode;
import com.hotel.packcheck.enums.TaskType;
import com.hotel.packcheck.exception.TaskRejectedException;
import com.hotel.packcheck.repository.CartRepository;
import com.hotel.packcheck.service.CartFloorStateService;
import com.hotel.packcheck.service.CartWebSocketService;
import com.hotel.packcheck.service.FirebaseRealtimeService;
import com.hotel.packcheck.service.FloorConfigurationService;
import org.eclipse.paho.mqttv5.client.MqttClient;
import org.eclipse.paho.mqttv5.common.MqttMessage;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.ArgumentCaptor;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;
import tools.jackson.databind.ObjectMapper;

import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.Map;
import java.util.Optional;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyList;
import static org.mockito.ArgumentMatchers.anyLong;
import static org.mockito.ArgumentMatchers.anyMap;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.doAnswer;
import static org.mockito.Mockito.lenient;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;
import static org.mockito.Mockito.when;

@ExtendWith(MockitoExtension.class)
class MqttServiceRoutingTest {

    @Mock
    private FloorConfigurationService floorConfigurationService;

    @Mock
    private FirebaseRealtimeService firebaseRealtimeService;

    @Mock
    private CartRepository cartRepository;

    @Mock
    private CartWebSocketService cartWebSocketService;

    private MqttConfig mqttConfig;
    private CartFloorStateService cartFloorStateService;
    private MqttClient mqttClient;
    private MqttService service;

    @BeforeEach
    void setUp() throws Exception {
        mqttConfig = new MqttConfig();
        MqttConfig.Topics topics = new MqttConfig.Topics();
        topics.setStatus("packcheck/v1/hotel/+/cart/+/status");
        topics.setTask("packcheck/v1/hotel/+/cart/+/task");
        topics.setFloor("packcheck/v1/hotel/+/cart/+/floor");
        topics.setMode("packcheck/v1/hotel/+/cart/+/mode");
        mqttConfig.setTopics(topics);
        mqttConfig.setLegacyTopicsEnabled(false);
        mqttConfig.setTaskAckTimeoutMs(250L);

        cartFloorStateService = new CartFloorStateService();
        mqttClient = mock(MqttClient.class);

        service = new MqttService(
                mqttConfig,
                floorConfigurationService,
                new ObjectMapper(),
                firebaseRealtimeService,
                cartFloorStateService,
                cartRepository,
                cartWebSocketService
        );
        setField(service, "mqttClient", mqttClient);

        lenient().when(floorConfigurationService.getFloorFromScannedBssids(anyLong(), any()))
                .thenReturn(null);
    }

    @Test
    void routesInboundStatusForSameCartIdToCorrectHotelAndIsolatedFloorAndRtdbState() throws Exception {
        Cart hotel1Cart = cart("CRT-10", 1L);
        Cart hotel2Cart = cart("CRT-10", 2L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 1L))
                .thenReturn(Optional.of(hotel1Cart));
        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 2L))
                .thenReturn(Optional.of(hotel2Cart));
        when(floorConfigurationService.getFloorFromScannedBssids(eq(1L), anyList()))
                .thenReturn(3);
        when(floorConfigurationService.getFloorFromScannedBssids(eq(2L), anyList()))
                .thenReturn(1);

        String payloadWithBssid = """
                {
                  "taskStatus": "IN_PROGRESS",
                  "occupancy": "OCCUPIED",
                  "motion": "MOVING",
                  "battery": 88,
                  "bssids": [{"mac": "AA:BB:CC:DD:EE:01", "rssi": -55}]
                }
                """;

        service.messageArrived(
                "packcheck/v1/hotel/1/cart/CRT-10/status",
                message(payloadWithBssid)
        );
        service.messageArrived(
                "packcheck/v1/hotel/2/cart/CRT-10/status",
                message(payloadWithBssid)
        );

        // Floor updates must go to separate hotel-scoped topics
        ArgumentCaptor<String> floorTopics = ArgumentCaptor.forClass(String.class);
        ArgumentCaptor<MqttMessage> floorMsgs = ArgumentCaptor.forClass(MqttMessage.class);
        verify(mqttClient, org.mockito.Mockito.times(2))
                .publish(floorTopics.capture(), floorMsgs.capture());
        assertEquals(
                List.of("packcheck/v1/hotel/1/cart/CRT-10/floor", "packcheck/v1/hotel/2/cart/CRT-10/floor"),
                floorTopics.getAllValues()
        );

        // RTDB status updates must go strictly to each hotel's namespace
        @SuppressWarnings("unchecked")
        ArgumentCaptor<Map<String, Object>> rtdbCaptor = ArgumentCaptor.forClass(Map.class);
        verify(firebaseRealtimeService).updateCartStatus(eq(1L), eq("CRT-10"), rtdbCaptor.capture());
        assertEquals(1L, rtdbCaptor.getValue().get("hotelId"));
        assertEquals(3, rtdbCaptor.getValue().get("floor"));

        verify(firebaseRealtimeService).updateCartStatus(eq(2L), eq("CRT-10"), rtdbCaptor.capture());
        assertEquals(2L, rtdbCaptor.getValue().get("hotelId"));
        assertEquals(1, rtdbCaptor.getValue().get("floor"));

        // Follow-up status for hotel 1 without bssids must recall hotel 1's last known floor (3), not hotel 2's (1)
        String payloadWithoutBssid = """
                {
                  "taskStatus": "IDLE",
                  "occupancy": "EMPTY",
                  "motion": "STATIONARY",
                  "battery": 87
                }
                """;
        service.messageArrived(
                "packcheck/v1/hotel/1/cart/CRT-10/status",
                message(payloadWithoutBssid)
        );

        verify(firebaseRealtimeService, org.mockito.Mockito.times(2))
                .updateCartStatus(eq(1L), eq("CRT-10"), rtdbCaptor.capture());
        assertEquals(3, rtdbCaptor.getValue().get("floor"));
        verify(cartRepository, never()).findAllByCanonicalCartId(anyString());
    }

    @Test
    void publishesTaskFloorAndModeUsingHotelScopedTopics() throws Exception {
        service.publishTaskRequest(12L, "CRT-05", 4, "412", TaskType.CHECK_OUT);
        service.publishFloorUpdate(12L, "CRT-05", 4);
        service.publishModeUpdate(12L, "CRT-05", CartMode.MAINTENANCE);

        ArgumentCaptor<String> topicCaptor = ArgumentCaptor.forClass(String.class);
        ArgumentCaptor<MqttMessage> msgCaptor = ArgumentCaptor.forClass(MqttMessage.class);
        verify(mqttClient, org.mockito.Mockito.times(3))
                .publish(topicCaptor.capture(), msgCaptor.capture());

        assertEquals(
                List.of(
                        "packcheck/v1/hotel/12/cart/CRT-05/task",
                        "packcheck/v1/hotel/12/cart/CRT-05/floor",
                        "packcheck/v1/hotel/12/cart/CRT-05/mode"
                ),
                topicCaptor.getAllValues()
        );
        assertFalse(msgCaptor.getAllValues().get(0).isRetained());
    }

    @Test
    void rejectsMalformedTopicsAndMismatchedIdentifiers() {
        List<String> malformedTopics = List.of(
                "",
                "packcheck/v1/hotel//cart/CRT-10/status",
                "packcheck/v1/hotel/abc/cart/CRT-10/status",
                "packcheck/v1/hotel/0/cart/CRT-10/status",
                "packcheck/v1/hotel/-5/cart/CRT-10/status",
                "packcheck/v1/hotel/+/cart/CRT-10/status",
                "packcheck/v1/hotel/1/cart//status",
                "packcheck/v1/hotel/1/cart/+/status",
                "packcheck/v1/hotel/1/cart/#/status",
                "packcheck/v1/hotel/1/cart/CRT-10/status/",
                "packcheck/v1/cart/CRT-10/status"
        );

        String validJson = "{\"taskStatus\":\"IDLE\",\"occupancy\":\"EMPTY\",\"motion\":\"STATIONARY\",\"battery\":90}";

        for (String topic : malformedTopics) {
            service.messageArrived(topic, message(validJson));
        }

        verifyNoInteractions(cartRepository);
        verifyNoInteractions(firebaseRealtimeService);
        verifyNoInteractions(mqttClient);
    }

    @Test
    void rejectsMismatchedHotelIdOrCartIdInPayload() {
        Cart hotel1Cart = cart("CRT-10", 1L);
        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 1L))
                .thenReturn(Optional.of(hotel1Cart));

        service.messageArrived(
                "packcheck/v1/hotel/1/cart/CRT-10/status",
                message("{\"hotelId\":2,\"taskStatus\":\"IDLE\",\"occupancy\":\"EMPTY\",\"motion\":\"STATIONARY\",\"battery\":90}")
        );
        service.messageArrived(
                "packcheck/v1/hotel/1/cart/CRT-10/status",
                message("{\"hotelId\":1,\"cartId\":\"CRT-99\",\"taskStatus\":\"IDLE\",\"occupancy\":\"EMPTY\",\"motion\":\"STATIONARY\",\"battery\":90}")
        );

        verifyNoInteractions(firebaseRealtimeService);
        verifyNoInteractions(mqttClient);
    }

    @Test
    void rejectsOutboundPublishingWithMissingOrMalformedHotelOrCartIds() {
        assertThrows(IllegalArgumentException.class,
                () -> service.publishTaskRequest(null, "CRT-10", 1, "101", TaskType.CHECK_IN));
        assertThrows(IllegalArgumentException.class,
                () -> service.publishTaskRequest(0L, "CRT-10", 1, "101", TaskType.CHECK_IN));
        assertThrows(IllegalArgumentException.class,
                () -> service.publishModeUpdate(1L, "CRT/10", CartMode.ACTIVE));
        assertThrows(IllegalArgumentException.class,
                () -> service.publishFloorUpdate(1L, "CRT+10", 2));
        verifyNoInteractions(mqttClient);
    }

    @Test
    void legacyCompatibilityModeRoutesUniqueCartAndRejectsAmbiguousMultiHotelCart() {
        mqttConfig.setLegacyTopicsEnabled(true);
        Cart uniqueCart = cart("CRT-99", 5L);
        when(cartRepository.findAllByCanonicalCartId("CRT-99"))
                .thenReturn(List.of(uniqueCart));

        String json = "{\"taskStatus\":\"IDLE\",\"occupancy\":\"EMPTY\",\"motion\":\"STATIONARY\",\"battery\":80}";
        service.messageArrived("packcheck/v1/cart/CRT-99/status", message(json));

        verify(firebaseRealtimeService).updateCartStatus(eq(5L), eq("CRT-99"), anyMap());

        // Now simulate ambiguity when two hotels share CRT-10
        when(cartRepository.findAllByCanonicalCartId("CRT-10"))
                .thenReturn(List.of(cart("CRT-10", 1L), cart("CRT-10", 2L)));

        service.messageArrived("packcheck/v1/cart/CRT-10/status", message(json));
        verify(firebaseRealtimeService, never()).updateCartStatus(anyLong(), eq("CRT-10"), anyMap());
    }

    @Test
    void parsesRefusedAndTaskIdIntoFirebaseAndWebSocketAndClearsRefusalOnNextPulse() {
        Cart cart = cart("CRT-10", 1L);
        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 1L))
                .thenReturn(Optional.of(cart));

        String refusedJson = """
                {
                  "taskId": "task-req-42",
                  "taskStatus": "IN_PROGRESS",
                  "refused": "busy",
                  "occupancy": "OCCUPIED",
                  "motion": "MOVING",
                  "battery": 75
                }
                """;
        service.messageArrived("packcheck/v1/hotel/1/cart/CRT-10/status", message(refusedJson));

        @SuppressWarnings("unchecked")
        ArgumentCaptor<Map<String, Object>> rtdbCaptor = ArgumentCaptor.forClass(Map.class);
        verify(firebaseRealtimeService).updateCartStatus(eq(1L), eq("CRT-10"), rtdbCaptor.capture());
        assertEquals("task-req-42", rtdbCaptor.getValue().get("taskId"));
        assertEquals("BUSY", rtdbCaptor.getValue().get("refused"));

        ArgumentCaptor<CartWebSocketStatus> wsCaptor = ArgumentCaptor.forClass(CartWebSocketStatus.class);
        verify(cartWebSocketService).publishCartStatus(wsCaptor.capture());
        assertEquals(1L, wsCaptor.getValue().getHotelId());
        assertEquals("CRT-10", wsCaptor.getValue().getCartId());
        assertEquals("task-req-42", wsCaptor.getValue().getTaskId());
        assertEquals("BUSY", wsCaptor.getValue().getRefused());

        String normalJson = """
                {
                  "taskId": "task-active-1",
                  "taskStatus": "IN_PROGRESS",
                  "occupancy": "OCCUPIED",
                  "motion": "MOVING",
                  "battery": 74
                }
                """;
        service.messageArrived("packcheck/v1/hotel/1/cart/CRT-10/status", message(normalJson));

        verify(firebaseRealtimeService, org.mockito.Mockito.times(2))
                .updateCartStatus(eq(1L), eq("CRT-10"), rtdbCaptor.capture());
        assertEquals("task-active-1", rtdbCaptor.getValue().get("taskId"));
        assertNull(rtdbCaptor.getValue().get("refused"));
    }

    @Test
    void dispatchTaskRequestAcknowledgesWhenMatchingTaskIdBecomesActive() throws Exception {
        Cart cart = cart("CRT-10", 1L);
        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 1L))
                .thenReturn(Optional.of(cart));

        doAnswer(invocation -> {
            String ackPayload = """
                    {
                      "taskId": "task-ack-1",
                      "taskStatus": "WAITING_FOR_ACCEPT",
                      "occupancy": "EMPTY",
                      "motion": "STATIONARY",
                      "battery": 95
                    }
                    """;
            service.messageArrived("packcheck/v1/hotel/1/cart/CRT-10/status", message(ackPayload));
            return null;
        }).when(mqttClient).publish(eq("packcheck/v1/hotel/1/cart/CRT-10/task"), any(MqttMessage.class));

        service.dispatchTaskRequest(1L, "CRT-10", 3, "301", TaskType.CHECK_IN, "task-ack-1");

        ArgumentCaptor<MqttMessage> msgCaptor = ArgumentCaptor.forClass(MqttMessage.class);
        verify(mqttClient).publish(eq("packcheck/v1/hotel/1/cart/CRT-10/task"), msgCaptor.capture());
        var sentNode = new ObjectMapper().readTree(new String(msgCaptor.getValue().getPayload(), StandardCharsets.UTF_8));
        assertEquals("task-ack-1", sentNode.get("taskId").asText());
    }

    @Test
    void dispatchTaskRequestRejectsDuplicateTaskIdWithoutReplacingExistingWaiter() throws Exception {
        mqttConfig.setTaskAckTimeoutMs(10000L);
        Cart cart = cart("CRT-10", 1L);
        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 1L))
                .thenReturn(Optional.of(cart));
        CountDownLatch publishStarted = new CountDownLatch(1);
        doAnswer(invocation -> {
            publishStarted.countDown();
            return null;
        }).when(mqttClient).publish(eq("packcheck/v1/hotel/1/cart/CRT-10/task"), any(MqttMessage.class));

        CompletableFuture<Void> firstRequest = CompletableFuture.runAsync(
                () -> service.dispatchTaskRequest(1L, "CRT-10", 2, "204", TaskType.CHECK_IN, "task-duplicate-1")
        );

        assertTrue(publishStarted.await(5, TimeUnit.SECONDS));

        TaskRejectedException ex = assertThrows(
                TaskRejectedException.class,
                () -> service.dispatchTaskRequest(1L, "CRT-10", 3, "301", TaskType.CHECK_IN, "task-duplicate-1")
        );
        assertEquals("DUPLICATE_TASK", ex.getReason());
        verify(mqttClient, org.mockito.Mockito.times(1))
                .publish(eq("packcheck/v1/hotel/1/cart/CRT-10/task"), any(MqttMessage.class));

        String ackPayload = """
                {
                  "taskId": "task-duplicate-1",
                  "taskStatus": "WAITING_FOR_ACCEPT",
                  "occupancy": "EMPTY",
                  "motion": "STATIONARY",
                  "battery": 95
                }
                """;
        service.messageArrived("packcheck/v1/hotel/1/cart/CRT-10/status", message(ackPayload));

        firstRequest.get(12, TimeUnit.SECONDS);
    }

    @Test
    void dispatchTaskRequestThrowsTaskRejectedWhenFirmwareRefusesOrIgnoresMismatchedTaskId() throws Exception {
        Cart cart = cart("CRT-10", 1L);
        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 1L))
                .thenReturn(Optional.of(cart));

        doAnswer(invocation -> {
            // Unrelated task status for a different taskId must not satisfy this dispatch
            String otherPayload = """
                    {
                      "taskId": "other-task",
                      "taskStatus": "IN_PROGRESS",
                      "occupancy": "OCCUPIED",
                      "motion": "MOVING",
                      "battery": 80
                    }
                    """;
            service.messageArrived("packcheck/v1/hotel/1/cart/CRT-10/status", message(otherPayload));

            String refusedPayload = """
                    {
                      "taskId": "task-busy-2",
                      "taskStatus": "IN_PROGRESS",
                      "refused": "BUSY",
                      "occupancy": "OCCUPIED",
                      "motion": "MOVING",
                      "battery": 80
                    }
                    """;
            service.messageArrived("packcheck/v1/hotel/1/cart/CRT-10/status", message(refusedPayload));
            return null;
        }).when(mqttClient).publish(eq("packcheck/v1/hotel/1/cart/CRT-10/task"), any(MqttMessage.class));

        TaskRejectedException ex = assertThrows(
                TaskRejectedException.class,
                () -> service.dispatchTaskRequest(1L, "CRT-10", 2, "204", TaskType.CHECK_IN, "task-busy-2")
        );
        assertEquals("BUSY", ex.getReason());
        assertEquals("task-busy-2", ex.getTaskId());
    }

    @Test
    void dispatchTaskRequestThrowsNoAckConflictWhenCartNeverResponds() {
        mqttConfig.setTaskAckTimeoutMs(40L);

        TaskRejectedException ex = assertThrows(
                TaskRejectedException.class,
                () -> service.dispatchTaskRequest(1L, "CRT-10", 2, "204", TaskType.CHECK_IN, "task-timeout-1")
        );
        assertEquals("NO_ACK", ex.getReason());
        assertEquals("task-timeout-1", ex.getTaskId());
    }

    @Test
    void parsesOnlineAndOtaStateTopicsWithoutDroppingOrCrossRouting() {
        var online = MqttService.parseTopic("packcheck/v1/hotel/4/cart/CRT-10/online");
        assertEquals(4L, online.hotelId());
        assertEquals("CRT-10", online.cartId());
        assertEquals("online", online.channel());
        assertFalse(online.legacy());

        var otaState = MqttService.parseTopic("packcheck/v1/hotel/4/cart/CRT-10/ota/state");
        assertEquals(4L, otaState.hotelId());
        assertEquals("CRT-10", otaState.cartId());
        assertEquals("ota/state", otaState.channel());
        assertFalse(otaState.legacy());

        assertThrows(IllegalArgumentException.class,
                () -> MqttService.parseTopic("packcheck/v1/hotel/4/cart/CRT-10/ota/other"));
        assertThrows(IllegalArgumentException.class,
                () -> MqttService.parseTopic("packcheck/v1/hotel/4/cart/CRT-10/status/extra"));
    }

    @Test
    void deterministicCartIdentityMatchesFirmwareAndRejectsCartUsernameForBackend() {
        assertEquals("h1-CRT012026", MqttService.buildCartClientId(1L, "CRT012026"));
        assertEquals("cart-h1-CRT012026", MqttService.buildCartUsername(1L, "CRT012026"));
        assertEquals("cart-h2-CRT012026", MqttService.buildCartUsername(2L, "CRT012026"));

        MqttService.validateBackendIdentity("packcheck-backend");
        assertThrows(IllegalArgumentException.class, () -> MqttService.validateBackendIdentity(null));
        assertThrows(IllegalArgumentException.class, () -> MqttService.validateBackendIdentity("   "));
        assertThrows(IllegalArgumentException.class, () -> MqttService.validateBackendIdentity("cart-h1-CRT012026"));
        assertThrows(IllegalArgumentException.class, () -> MqttService.validateBackendIdentity("CART-shared"));

        // Shared development credentials must be rejected in production configuration
        for (String sharedUser : List.of("shared", "shared-dev", "dev", "local", "test", "guest", "admin", "packcheck-dev")) {
            assertThrows(
                    IllegalArgumentException.class,
                    () -> MqttService.validateBackendIdentity(sharedUser, false, "broker.emqxsl.com")
            );
        }
        // Local-dev flag cannot be enabled against managed cloud brokers
        assertThrows(
                IllegalArgumentException.class,
                () -> MqttService.validateBackendIdentity("shared-dev", true, "cluster1.emqxsl.com")
        );
        assertThrows(
                IllegalArgumentException.class,
                () -> MqttService.validateBackendIdentity("shared-dev", true, "cluster1.s1.eu.hivemq.cloud")
        );
        // Allowed only for local development broker
        MqttService.validateBackendIdentity("shared-dev", true, "localhost");
    }

    @Test
    void publishTaskRequestNeverSetsRetainedFlag() throws Exception {
        service.publishTaskRequest(1L, "CRT-10", 2, "202", TaskType.CHECK_IN, "task-nonret-1");

        ArgumentCaptor<MqttMessage> msgCaptor = ArgumentCaptor.forClass(MqttMessage.class);
        verify(mqttClient).publish(eq("packcheck/v1/hotel/1/cart/CRT-10/task"), msgCaptor.capture());
        assertFalse(msgCaptor.getValue().isRetained());
    }

    private static Cart cart(String cartId, long hotelId) {
        Hotel hotel = new Hotel();
        hotel.setHotelId(hotelId);
        hotel.setHotelName("Hotel " + hotelId);

        Cart cart = new Cart();
        cart.setCartId(cartId);
        cart.setCanonicalCartId(cartId.toUpperCase());
        cart.setHotel(hotel);
        return cart;
    }

    private static MqttMessage message(String json) {
        return new MqttMessage(json.getBytes(StandardCharsets.UTF_8));
    }

    private static void setField(Object target, String name, Object value) throws Exception {
        Field field = target.getClass().getDeclaredField(name);
        field.setAccessible(true);
        field.set(target, value);
    }
}
