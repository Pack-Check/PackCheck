package com.hotel.packcheck.telemetry;

import com.google.firebase.FirebaseApp;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.cart.service.CartService;
import com.hotel.packcheck.dispatch.domain.TaskType;
import com.hotel.packcheck.dispatch.dto.TaskRequest;
import com.hotel.packcheck.dispatch.service.TaskService;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.hotel.domain.HotelRepository;
import com.hotel.packcheck.telemetry.firebase.FirebaseRealtimeService;
import com.hotel.packcheck.telemetry.mqtt.MqttConnection;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.mockito.ArgumentCaptor;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.test.context.bean.override.mockito.MockitoBean;
import org.springframework.test.context.bean.override.mockito.MockReset;

import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

import static org.junit.jupiter.api.Assertions.assertDoesNotThrow;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.mockito.ArgumentMatchers.anyBoolean;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.clearInvocations;
import static org.mockito.Mockito.doAnswer;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;

/**
 * Cart messages through the real Spring beans: topic, database lookup, JSON
 * mapper and events. Only the broker connection and Firebase are replaced.
 */
@SpringBootTest(properties = {
        "DB_URL=jdbc:h2:mem:cart_message_flow;DB_CLOSE_DELAY=-1",
        "DB_USERNAME=sa",
        "DB_PASSWORD=",
        "spring.datasource.driver-class-name=org.h2.Driver",
        "spring.jpa.hibernate.ddl-auto=create-drop",
        "spring.flyway.enabled=false",
        "GOOGLE_CLIENT_ID=test-client-id",
        "GOOGLE_CLIENT_SECRET=test-client-secret",
        "FIREBASE_DATABASE_URL=https://test.firebaseio.com",
        "FIREBASE_CREDENTIALS_PATH=test-service-account.json",
        "MQTT_BROKER=localhost",
        "MQTT_USERNAME=test",
        "MQTT_PASSWORD=test",
        "JWT_SECRET=PackCheckTestSecretKeyMustBeAtLeast32BytesLong",
        "JWT_EXPIRATION=86400000"
})
class CartMessageFlowIntegrationTest {

    private static final AtomicInteger CART_NUMBER = new AtomicInteger(100);

    @MockitoBean
    FirebaseApp firebaseApp;

    @MockitoBean
    FirebaseRealtimeService firebase;

    // Not reset: the router registers its handler once, while the context starts
    @MockitoBean(reset = MockReset.NONE)
    MqttConnection mqttConnection;

    @Autowired
    private HotelRepository hotelRepository;

    @Autowired
    private CartService cartService;

    @Autowired
    private TaskService taskService;

    @Autowired
    private CartStateStore stateStore;

    private MqttConnection.MessageHandler cartSends;
    private Hotel hotel;
    private String cartId;

    @BeforeEach
    void setUp() {
        if (registeredHandler == null) {
            ArgumentCaptor<MqttConnection.MessageHandler> handler =
                    ArgumentCaptor.forClass(MqttConnection.MessageHandler.class);
            verify(mqttConnection).setMessageHandler(handler.capture());
            registeredHandler = handler.getValue();
        }
        cartSends = registeredHandler;
        clearInvocations(mqttConnection);

        hotel = new Hotel();
        hotel.setHotelName("Flow Hotel");
        hotel.setCountry("India");
        hotel.setState("Karnataka");
        hotel.setCity("Belagavi");
        hotel.setPostalCode("590001");
        hotel.setNumberOfFloors(5);
        hotel = hotelRepository.save(hotel);

        cartId = "CRT-" + CART_NUMBER.incrementAndGet();
        cartService.addCart(cartId, hotel);
    }

    private static MqttConnection.MessageHandler registeredHandler;

    @Test
    void statusReachesTheHotelThatOwnsTheCart() {
        // A full connect message of firmware v0.15.3, plus a field from a future version
        cartSends.handle(topic("status"), """
                {"taskStatus":"IDLE","occupancy":"EMPTY","motion":"STATIONARY","floor":3,"battery":90,
                 "fault":"NONE","fw":"0.15.3","rssi":-58,"up":42,"somethingNew":{"a":1}}""", false);

        Map<String, Object> fields = firebaseWrite();
        assertEquals(hotel.getHotelId(), fields.get("hotelId"));
        assertEquals(3, fields.get("floor"));
        assertEquals("0.15.3", stateStore.find(cartId).orElseThrow().firmware());
    }

    @Test
    void cartThatMissedItsMaintenanceModeGetsItOnConnect() throws Exception {
        cartService.updateCartMode(cartId, hotel.getHotelId(), CartMode.MAINTENANCE);
        verify(mqttConnection).publish(topic("mode"), "{\"mode\":\"MAINTENANCE\"}", true);

        cartSends.handle(topic("status"),
                "{\"taskStatus\":\"IDLE\",\"fault\":\"NONE\",\"up\":3}", false);

        verify(mqttConnection).publishAsync(topic("mode"), "{\"mode\":\"MAINTENANCE\"}", true);
    }

    @Test
    void taskRequestIsAnsweredByTheCartsStatus() throws Exception {
        doAnswer(invocation -> {
            cartSends.handle(topic("status"),
                    "{\"taskStatus\":\"WAITING_FOR_ACCEPT\",\"taskId\":\"T-10\"}", false);
            return null;
        }).when(mqttConnection).publish(eq(topic("task")), anyString(), anyBoolean());

        TaskRequest request = new TaskRequest();
        request.setCartId(cartId);
        request.setRequestedFloor(2);
        request.setRequestedRoom("215");
        request.setTaskType(TaskType.CHECK_IN);
        request.setTaskId("T-10");

        assertDoesNotThrow(() -> taskService.sendTaskRequest(request, hotel));
        verify(mqttConnection).publish(eq(topic("task")), anyString(), eq(false));
    }

    @Test
    void messagesThatDoNotBelongToARegisteredCartAreIgnored() {
        String status = "{\"taskStatus\":\"IDLE\"}";
        cartSends.handle("packcheck/v1/cart/NOT-REGISTERED/status", status, false);
        cartSends.handle("packcheck/v1/hotel/" + hotel.getHotelId() + "/cart/" + cartId + "/status",
                status, false);
        cartSends.handle(topic("status"), "not json", false);
        cartSends.handle(topic("online"), "", true);

        verifyNoInteractions(firebase);
    }

    private String topic(String channel) {
        return "packcheck/v1/cart/" + cartId + "/" + channel;
    }

    @SuppressWarnings("unchecked")
    private Map<String, Object> firebaseWrite() {
        ArgumentCaptor<Map<String, Object>> fields = ArgumentCaptor.forClass(Map.class);
        verify(firebase).updateCartStatus(eq(hotel.getHotelId()), eq(cartId), fields.capture());
        return fields.getValue();
    }
}
