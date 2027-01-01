package com.hotel.packcheck.telemetry.handler;

import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.telemetry.event.CartStatusReceived;
import com.hotel.packcheck.telemetry.firebase.FirebaseRealtimeService;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.telemetry.state.CartState;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.CsvSource;
import org.mockito.ArgumentCaptor;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;
import org.springframework.context.ApplicationEventPublisher;
import tools.jackson.databind.ObjectMapper;

import java.util.Map;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.atLeastOnce;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.verify;

@ExtendWith(MockitoExtension.class)
class CartStatusHandlerTest {

    private static final long NOW = 1_800_000_000_000L;

    @Mock
    private FirebaseRealtimeService firebase;

    @Mock
    private MqttService mqttService;

    @Mock
    private ApplicationEventPublisher events;

    private final CartStateStore store = new CartStateStore();
    private CartStatusHandler handler;

    @BeforeEach
    void setUp() {
        handler = new CartStatusHandler(store, firebase, mqttService, events);
    }

    @Test
    void writesEveryStatusFieldToFirebase() {
        handle(cart(CartMode.ACTIVE), """
                {"taskStatus":"IN_PROGRESS","taskId":"T-10","occupancy":"OCCUPIED","motion":"MOVING",
                 "floor":2,"battery":85,"fault":"NONE"}""");

        Map<String, Object> fields = lastFirebaseWrite();
        assertEquals(7L, fields.get("hotelId"));
        assertEquals("CRT-10", fields.get("cartId"));
        assertEquals("IN_PROGRESS", fields.get("taskStatus"));
        assertEquals("T-10", fields.get("taskId"));
        assertEquals("OCCUPIED", fields.get("occupancy"));
        assertEquals("MOVING", fields.get("motion"));
        assertEquals(2, fields.get("floor"));
        assertEquals(85, fields.get("battery"));
        assertEquals("NONE", fields.get("fault"));
        assertEquals(false, fields.get("updating"));
        assertEquals(NOW, fields.get("updatedAt"));
        assertNull(fields.get("refused"));
    }

    @Test
    void unknownFloorAndBatteryAreStoredAsSent() {
        handle(cart(CartMode.ACTIVE), status("IDLE", "\"floor\":-1,\"battery\":-1,\"fault\":\"NONE\""));

        assertEquals(-1, lastFirebaseWrite().get("floor"));
        assertEquals(-1, lastFirebaseWrite().get("battery"));
    }

    @Test
    void refusalDoesNotReplaceTheActiveTask() {
        Cart cart = cart(CartMode.ACTIVE);
        handle(cart, status("IN_PROGRESS", "\"taskId\":\"active\""));
        handle(cart, status("IN_PROGRESS", "\"taskId\":\"rejected\",\"refused\":\"busy\""));

        Map<String, Object> fields = lastFirebaseWrite();
        assertFalse(fields.containsKey("taskId"), "a missing key leaves the value in Firebase unchanged");
        assertEquals("BUSY", fields.get("refused"));
        assertEquals("active", state().activeTaskId());

        // Whoever waits for the rejected task is still told about it
        CartStatusReceived event = lastEvent();
        assertEquals("rejected", event.taskId());
        assertEquals("BUSY", event.refused());

        handle(cart, status("IDLE", "\"fault\":\"NONE\""));
        assertTrue(lastFirebaseWrite().containsKey("taskId"));
        assertNull(lastFirebaseWrite().get("taskId"));
        assertNull(lastFirebaseWrite().get("refused"));
    }

    @Test
    void eventFromWhileOfflineGetsTheTimeItHappened() {
        handle(cart(CartMode.ACTIVE), status("COMPLETED", "\"taskId\":\"T-10\",\"ago\":90"));

        assertEquals(NOW - 90_000L, lastFirebaseWrite().get("updatedAt"));
        assertEquals(NOW - 90_000L, lastEvent().occurredAt());
    }

    @Test
    void connectMessageKeepsBootTimeAndFirmware() {
        Cart cart = cart(CartMode.ACTIVE);
        handle(cart, status("IDLE", "\"fault\":\"NONE\",\"fw\":\"0.15.3\",\"rssi\":-60,\"up\":120"));
        handle(cart, status("IDLE", "\"fault\":\"NONE\""));

        assertEquals(NOW - 120_000L, state().bootedAt());
        assertEquals("0.15.3", state().firmware());
    }

    @Test
    void connectMessageEndsAnUpdateButOtherStatusDoesNot() {
        Cart cart = cart(CartMode.ACTIVE);
        store.update("CRT-10", current -> current.withUpdating(true));

        handle(cart, status("IDLE", "\"fault\":\"NONE\""));
        assertEquals(true, lastFirebaseWrite().get("updating"));

        handle(cart, status("IDLE", "\"fault\":\"NONE\",\"up\":5"));
        assertEquals(false, lastFirebaseWrite().get("updating"));
    }

    @ParameterizedTest
    @CsvSource({
            "NONE,        MAINTENANCE, true",
            "MAINTENANCE, ACTIVE,      true",
            "NONE,        ACTIVE,      false",
            "MAINTENANCE, MAINTENANCE, false",
            "SENSOR,      MAINTENANCE, false",
            "CALIBRATION, MAINTENANCE, false"
    })
    void modeIsSentAgainOnlyWhenTheConnectedCartReportsAnother(
            String fault, CartMode registered, boolean sent) {

        handle(cart(registered), status("IDLE", "\"fault\":\"" + fault + "\",\"up\":5"));

        if (sent) {
            verify(mqttService).republishMode("CRT-10", registered);
        } else {
            verify(mqttService, never()).republishMode(any(), any());
        }
    }

    @Test
    void modeIsNotComparedOutsideAConnectMessage() {
        handle(cart(CartMode.MAINTENANCE), status("IDLE", "\"fault\":\"NONE\""));

        verify(mqttService, never()).republishMode(any(), any());
    }

    private void handle(Cart cart, String json) {
        handler.handle(cart, new ObjectMapper().readValue(json, CartStatusMessage.class), NOW);
    }

    private static String status(String taskStatus, String extraFields) {
        return "{\"taskStatus\":\"" + taskStatus + "\"," + extraFields + "}";
    }

    private CartState state() {
        return store.find("CRT-10").orElseThrow();
    }

    @SuppressWarnings("unchecked")
    private Map<String, Object> lastFirebaseWrite() {
        ArgumentCaptor<Map<String, Object>> fields = ArgumentCaptor.forClass(Map.class);
        verify(firebase, atLeastOnce()).updateCartStatus(eq(7L), eq("CRT-10"), fields.capture());
        return fields.getValue();
    }

    private CartStatusReceived lastEvent() {
        ArgumentCaptor<Object> event = ArgumentCaptor.forClass(Object.class);
        verify(events, atLeastOnce()).publishEvent(event.capture());
        return (CartStatusReceived) event.getValue();
    }

    static Cart cart(CartMode mode) {
        Hotel hotel = new Hotel();
        hotel.setHotelId(7L);

        Cart cart = new Cart();
        cart.setCartId("CRT-10");
        cart.setCanonicalCartId("CRT-10");
        cart.setMode(mode);
        cart.setHotel(hotel);
        return cart;
    }
}
