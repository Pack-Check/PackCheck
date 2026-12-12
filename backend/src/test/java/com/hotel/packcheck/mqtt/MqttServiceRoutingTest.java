package com.hotel.packcheck.mqtt;

import com.hotel.packcheck.config.MqttConfig;
import com.hotel.packcheck.entity.Cart;
import com.hotel.packcheck.entity.Hotel;
import com.hotel.packcheck.enums.CartMode;
import com.hotel.packcheck.enums.TaskType;
import com.hotel.packcheck.repository.CartRepository;
import com.hotel.packcheck.service.CartFloorStateService;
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

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyList;
import static org.mockito.ArgumentMatchers.anyLong;
import static org.mockito.ArgumentMatchers.anyMap;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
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

        cartFloorStateService = new CartFloorStateService();
        mqttClient = mock(MqttClient.class);

        service = new MqttService(
                mqttConfig,
                floorConfigurationService,
                new ObjectMapper(),
                firebaseRealtimeService,
                cartFloorStateService,
                cartRepository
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
