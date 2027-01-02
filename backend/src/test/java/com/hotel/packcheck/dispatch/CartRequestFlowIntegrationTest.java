package com.hotel.packcheck.dispatch;

import com.google.firebase.FirebaseApp;
import com.hotel.packcheck.account.domain.Admin;
import com.hotel.packcheck.account.domain.AdminRepository;
import com.hotel.packcheck.account.domain.BellboyHead;
import com.hotel.packcheck.account.domain.BellboyHeadRepository;
import com.hotel.packcheck.auth.security.JwtUtility;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.cart.service.CartService;
import com.hotel.packcheck.dispatch.domain.CartRequest;
import com.hotel.packcheck.dispatch.domain.CartRequestRepository;
import com.hotel.packcheck.dispatch.domain.FailureReason;
import com.hotel.packcheck.dispatch.domain.RequestStatus;
import com.hotel.packcheck.dispatch.domain.TaskType;
import com.hotel.packcheck.dispatch.service.CartRequestStore;
import com.hotel.packcheck.dispatch.service.WatchdogDriver;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.hotel.domain.HotelRepository;
import com.hotel.packcheck.telemetry.firebase.FirebaseRealtimeService;
import com.hotel.packcheck.telemetry.mqtt.MqttConnection;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.mockito.ArgumentCaptor;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.boot.webmvc.test.autoconfigure.AutoConfigureMockMvc;
import org.springframework.context.annotation.Import;
import org.springframework.dao.DataIntegrityViolationException;
import org.springframework.http.MediaType;
import org.springframework.test.context.bean.override.mockito.MockReset;
import org.springframework.test.context.bean.override.mockito.MockitoBean;
import org.springframework.test.web.servlet.MockMvc;
import org.springframework.test.web.servlet.ResultActions;

import java.time.Duration;
import java.time.Instant;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.Callable;
import java.util.concurrent.CyclicBarrier;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.atomic.AtomicInteger;

import static org.hamcrest.Matchers.hasSize;
import static org.hamcrest.Matchers.nullValue;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.anyBoolean;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.contains;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.doAnswer;
import static org.mockito.Mockito.doThrow;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.reset;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;
import static org.springframework.test.web.servlet.request.MockMvcRequestBuilders.delete;
import static org.springframework.test.web.servlet.request.MockMvcRequestBuilders.get;
import static org.springframework.test.web.servlet.request.MockMvcRequestBuilders.post;
import static org.springframework.test.web.servlet.result.MockMvcResultMatchers.content;
import static org.springframework.test.web.servlet.result.MockMvcResultMatchers.jsonPath;
import static org.springframework.test.web.servlet.result.MockMvcResultMatchers.status;

/**
 * The Phase 4 rules from the web request to the database and the cart, through
 * the real beans. Only the broker connection and Firebase are replaced.
 */
@SpringBootTest(properties = {
        "DB_URL=jdbc:h2:mem:cart_request_flow;DB_CLOSE_DELAY=-1",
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
        "MQTT_TASK_ACK_TIMEOUT_MS=400",
        "JWT_SECRET=PackCheckTestSecretKeyMustBeAtLeast32BytesLong",
        "JWT_EXPIRATION=86400000"
})
@AutoConfigureMockMvc
@Import(WatchdogDriver.class)
class CartRequestFlowIntegrationTest {

    private static final AtomicInteger NUMBER = new AtomicInteger(500);
    private static MqttConnection.MessageHandler cartSends;

    @MockitoBean
    FirebaseApp firebaseApp;

    @MockitoBean
    FirebaseRealtimeService firebase;

    // Not reset automatically: the router registers its handler once, at the start
    @MockitoBean(reset = MockReset.NONE)
    MqttConnection broker;

    @Autowired
    private MockMvc mvc;
    @Autowired
    private JwtUtility jwt;
    @Autowired
    private HotelRepository hotels;
    @Autowired
    private AdminRepository admins;
    @Autowired
    private BellboyHeadRepository bellboyHeads;
    @Autowired
    private CartService cartService;
    @Autowired
    private CartRequestRepository requests;
    @Autowired
    private CartRequestStore store;
    @Autowired
    private WatchdogDriver watchdog;

    private Hotel hotel;
    private String cartId;
    private String admin;
    private String bellDesk;

    @BeforeEach
    void setUp() {
        if (cartSends == null) {
            ArgumentCaptor<MqttConnection.MessageHandler> handler =
                    ArgumentCaptor.forClass(MqttConnection.MessageHandler.class);
            verify(broker).setMessageHandler(handler.capture());
            cartSends = handler.getValue();
        }
        reset(broker);
        requests.deleteAll();

        int number = NUMBER.incrementAndGet();
        hotel = saveHotel("Hotel " + number);
        admin = saveAdmin(hotel, "admin" + number + "@hotel.test");
        bellDesk = saveBellDesk(hotel, "BBH-" + number);
        cartId = "CRT-" + number;
        cartService.addCart(cartId, hotel);
    }

    // ------------------------------------------------------------------
    // The normal job, seen by two logins
    // ------------------------------------------------------------------

    @Test
    void requestSentByOneLoginIsFollowedByAnother() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215").andExpect(status().isOk()).andExpect(content().string("Task request sent"));

        list(bellDesk)
                .andExpect(jsonPath("$", hasSize(1)))
                .andExpect(jsonPath("$[0].cartId").value(cartId))
                .andExpect(jsonPath("$[0].floor").value(2))
                .andExpect(jsonPath("$[0].room").value("215"))
                .andExpect(jsonPath("$[0].taskType").value("CHECK_IN"))
                .andExpect(jsonPath("$[0].status").value("WAITING_FOR_ACCEPT"))
                .andExpect(jsonPath("$[0].reason").value(nullValue()))
                .andExpect(jsonPath("$[0].endedAt").value(nullValue()));

        cartReports("WAITING");
        cartReports("IN_PROGRESS");
        list(bellDesk).andExpect(jsonPath("$[0].status").value("IN_PROGRESS"));
        cartReports("CART_REACHED_GUEST");
        cartReports("COMPLETED");
        cartIsIdle();

        for (String login : List.of(admin, bellDesk)) {
            list(login)
                    .andExpect(jsonPath("$", hasSize(1)))
                    .andExpect(jsonPath("$[0].status").value("COMPLETED"));
        }
        CartRequest saved = only();
        assertTrue(saved.getAcceptedAt() != null && saved.getStartedAt() != null
                && saved.getReachedGuestAt() != null && saved.getEndedAt() != null);

        // The cart is free for the next one
        send(bellDesk, "1204").andExpect(status().isOk());
    }

    @Test
    void anotherHotelSeesAndChangesNothing() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215").andExpect(status().isOk());
        long id = only().getRequestId();

        int number = NUMBER.incrementAndGet();
        String stranger = saveAdmin(saveHotel("Other hotel"), "other" + number + "@hotel.test");

        list(stranger).andExpect(jsonPath("$", hasSize(0)));
        end(stranger, id, "cancel").andExpect(status().isNotFound());
        end(stranger, id, "complete").andExpect(status().isNotFound());
        send(stranger, "215").andExpect(status().isForbidden());
        assertEquals(RequestStatus.WAITING_FOR_ACCEPT, only().getStatus());

        mvc.perform(get("/packcheck/requests")).andExpect(status().isUnauthorized());
    }

    // ------------------------------------------------------------------
    // The cart does not take it
    // ------------------------------------------------------------------

    @Test
    void refusalIsSavedWithItsReason() throws Exception {
        doAnswer(invocation -> {
            String task = taskIdIn(invocation.getArgument(1));
            message("status", "{\"taskStatus\":\"IDLE\",\"taskId\":\"" + task + "\",\"refused\":\"NOT_READY\"}");
            return null;
        }).when(broker).publish(eq(topic("task")), anyString(), anyBoolean());

        send(admin, "215").andExpect(status().isConflict());

        assertFailed(FailureReason.NOT_READY);
        verifyCancels(0);
    }

    @Test
    void noAnswerIsCancelledOnTheCartAndALateAnswerToo() throws Exception {
        send(admin, "215")
                .andExpect(status().isConflict())
                .andExpect(content().string("Cart did not respond. Please try again."));

        assertFailed(FailureReason.NO_ANSWER);
        verifyCancels(1);

        cartReports("WAITING_FOR_ACCEPT"); // the task arrived after all
        assertFailed(FailureReason.NO_ANSWER);
        verifyCancels(2);
    }

    @Test
    void brokerFailureIsSaved() throws Exception {
        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .when(broker).publish(anyString(), anyString(), anyBoolean());

        assertThrows(Exception.class, () -> send(admin, "215"));

        assertFailed(FailureReason.NOT_SENT);
        verifyCancels(1);
    }

    @Test
    void cartThatCannotTakeItIsNotAskedAtAll() throws Exception {
        message("online", "{\"online\":false}");
        send(admin, "215").andExpect(status().isConflict())
                .andExpect(content().string("Cart is offline. Please select another cart."));
        assertFailed(FailureReason.OFFLINE);

        requests.deleteAll();
        message("online", "{\"online\":true}");
        message("status", "{\"taskStatus\":\"IDLE\",\"fault\":\"SENSOR\"}");
        send(admin, "215").andExpect(status().isConflict());
        assertFailed(FailureReason.FAULT);

        requests.deleteAll();
        message("status", "{\"taskStatus\":\"IDLE\",\"fault\":\"NONE\"}");
        message("ota/state", "{\"state\":\"DOWNLOADING\",\"version\":\"0.16.0\"}");
        send(admin, "215").andExpect(status().isConflict());
        assertFailed(FailureReason.UPDATING);

        requests.deleteAll();
        message("online", "{\"online\":true}");
        cartService.updateCartMode(cartId, hotel.getHotelId(), CartMode.MAINTENANCE);
        send(admin, "215").andExpect(status().isConflict());
        assertFailed(FailureReason.MAINTENANCE);

        verify(broker, never()).publish(eq(topic("task")), anyString(), anyBoolean());
    }

    @Test
    void cartWithLuggageIsNotAskedUntilItIsEmpty() throws Exception {
        message("status", "{\"taskStatus\":\"IDLE\",\"occupancy\":\"OCCUPIED\",\"fault\":\"NONE\"}");
        send(admin, "215").andExpect(status().isConflict())
                .andExpect(content().string("Cart already has luggage on it. Please select another cart."));
        assertFailed(FailureReason.OCCUPIED);
        verify(broker, never()).publish(eq(topic("task")), anyString(), anyBoolean());

        requests.deleteAll();
        message("status", "{\"taskStatus\":\"IDLE\",\"occupancy\":\"EMPTY\",\"fault\":\"NONE\"}");
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215").andExpect(status().isOk());

        // With bags on during a job the cart is busy, not "occupied"
        message("status", "{\"taskStatus\":\"CART_REACHED_GUEST\",\"taskId\":\"" + only().getTaskId()
                + "\",\"occupancy\":\"OCCUPIED\",\"fault\":\"NONE\"}");
        send(admin, "216").andExpect(status().isConflict())
                .andExpect(content().string("Cart is currently busy. Please try again shortly."));
    }

    @Test
    void invalidRoomIsNotSaved() throws Exception {
        send(admin, "Room 402").andExpect(status().isBadRequest());
        assertEquals(0, requests.count());
    }

    // ------------------------------------------------------------------
    // One active request per cart
    // ------------------------------------------------------------------

    @Test
    void secondRequestForTheSameCartIsRefused() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215").andExpect(status().isOk());
        send(bellDesk, "216").andExpect(status().isConflict())
                .andExpect(content().string("Cart is currently busy. Please try again shortly."));

        verify(broker, times(1)).publish(eq(topic("task")), anyString(), anyBoolean());
        list(admin).andExpect(jsonPath("$", hasSize(2)));
    }

    @Test
    void twoStaffPressingSendTogetherGetOneTask() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        ExecutorService staff = Executors.newFixedThreadPool(8);
        try {
            for (int round = 0; round < 10; round++) {
                requests.deleteAll();
                CyclicBarrier together = new CyclicBarrier(8);
                Callable<Integer> press = () -> {
                    together.await();
                    return send(admin, "215").andReturn().getResponse().getStatus();
                };
                int accepted = 0;
                for (Future<Integer> result : staff.invokeAll(Collections.nCopies(8, press))) {
                    int code = result.get();
                    assertTrue(code == 200 || code == 409, "unexpected status " + code);
                    accepted += code == 200 ? 1 : 0;
                }
                assertEquals(1, accepted);
                assertEquals(8, requests.count(), "refused attempts are saved too");
            }
        } finally {
            staff.shutdownNow();
        }
    }

    @Test
    void databaseItselfAllowsOneActiveRequestPerCart() {
        store.save(newRequest("T-1"));
        assertThrows(DataIntegrityViolationException.class, () -> store.save(newRequest("T-2")));
    }

    // ------------------------------------------------------------------
    // Staff buttons
    // ------------------------------------------------------------------

    @Test
    void cancelStopsTheCartAndHappensOnce() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");
        long id = only().getRequestId();

        end(bellDesk, id, "cancel").andExpect(status().isOk())
                .andExpect(jsonPath("$.status").value("CANCELLED"));
        verifyCancels(1);

        end(admin, id, "cancel").andExpect(status().isConflict());
        end(admin, id, "complete").andExpect(status().isConflict());
        verifyCancels(1);

        cartReports("WAITING"); // the cancel got lost
        verifyCancels(2);
        assertEquals(RequestStatus.CANCELLED, only().getStatus());
    }

    @Test
    void markAsDoneIsOnlyForACartThatCannotFinishItself() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");
        long id = only().getRequestId();
        String task = only().getTaskId();
        message("online", "{\"online\":true}");
        cartReportsFault("NONE", task);

        end(bellDesk, id, "complete").andExpect(status().isConflict())
                .andExpect(content().string("The cart is online and will complete this request itself."));
        assertEquals(RequestStatus.CART_REACHED_GUEST, only().getStatus());
        verifyCancels(0);

        message("online", "{\"online\":false}");
        end(bellDesk, id, "complete").andExpect(status().isOk())
                .andExpect(jsonPath("$.status").value("COMPLETED"));
        verifyCancels(1);

        // Already ended says so, also when the cart is back
        message("online", "{\"online\":true}");
        end(bellDesk, id, "complete").andExpect(status().isConflict())
                .andExpect(content().string("This request has already ended (COMPLETED)."));
        end(bellDesk, 999_999L, "complete").andExpect(status().isNotFound());
    }

    @Test
    void markAsDoneWorksForAFaultyCartAndAfterABackendRestart() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");
        message("online", "{\"online\":true}"); // all a new backend knows at first
        end(bellDesk, only().getRequestId(), "complete").andExpect(status().isOk());

        requests.deleteAll();
        send(admin, "215");
        cartReportsFault("SENSOR", only().getTaskId());
        end(bellDesk, only().getRequestId(), "complete").andExpect(status().isOk());
    }

    // ------------------------------------------------------------------
    // Time limits
    // ------------------------------------------------------------------

    @Test
    void nobodyAcceptsForAMinute() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");

        watchdog.checkAfter(Duration.ofSeconds(50));
        assertEquals(RequestStatus.WAITING_FOR_ACCEPT, only().getStatus());

        watchdog.checkAfter(Duration.ofSeconds(61));
        assertFailed(FailureReason.NOT_ACCEPTED);
        verifyCancels(1);
        list(admin).andExpect(jsonPath("$[0].reason").value("NOT_ACCEPTED"));
    }

    @Test
    void acceptedRequestHasNoTimeLimit() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");
        cartReports("WAITING");

        watchdog.checkAfter(Duration.ofHours(3));
        assertEquals(RequestStatus.WAITING, only().getStatus());
    }

    @Test
    void offlineCartMayHaveAnAcceptWaiting() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");
        message("online", "{\"online\":false}");

        watchdog.checkAfter(Duration.ofSeconds(90));
        message("online", "{\"online\":true}");
        watchdog.checkAfter(Duration.ofSeconds(95));
        assertEquals(RequestStatus.WAITING_FOR_ACCEPT, only().getStatus());

        watchdog.checkAfter(Duration.ofSeconds(101)); // back for more than 10 s, still nothing
        assertFailed(FailureReason.NOT_ACCEPTED);
    }

    @Test
    void idleWithoutCompletedIsALostTask() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");
        cartReports("IN_PROGRESS");
        cartIsIdle(); // restarted

        watchdog.checkAfter(Duration.ofSeconds(10));
        assertEquals(RequestStatus.IN_PROGRESS, only().getStatus());
        watchdog.checkAfter(Duration.ofSeconds(16));
        assertFailed(FailureReason.TASK_LOST);

        cartReports("COMPLETED"); // it was done, the message was only late
        assertEquals(RequestStatus.COMPLETED, only().getStatus());
    }

    @Test
    void completedThatWaitedOnTheCartArrivesAfterTheFirstIdle() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");
        cartReports("WAITING");
        cartIsIdle();
        message("status", "{\"taskStatus\":\"CART_REACHED_GUEST\",\"taskId\":\"" + only().getTaskId()
                + "\",\"ago\":120}");
        assertTrue(only().getIdleSince() != null, "an old message does not say the cart is busy now");
        message("status", "{\"taskStatus\":\"COMPLETED\",\"taskId\":\"" + only().getTaskId() + "\",\"ago\":60}");

        assertEquals(RequestStatus.COMPLETED, only().getStatus());
        watchdog.checkAfter(Duration.ofMinutes(5));
        assertEquals(RequestStatus.COMPLETED, only().getStatus());
    }

    @Test
    void backendRestartWhileWaitingForTheCart() {
        store.save(newRequest("T-1")); // SENT, and the thread that waited is gone
        watchdog.restarted();

        watchdog.checkAfter(Duration.ofSeconds(5));
        assertEquals(RequestStatus.SENT, only().getStatus());
        watchdog.checkAfter(Duration.ofSeconds(11));
        assertFailed(FailureReason.NO_ANSWER);
        verifyCancels(1);
    }

    // ------------------------------------------------------------------
    // Removal and cleanup
    // ------------------------------------------------------------------

    @Test
    void removingTheCartEndsItsRequestAndKeepsTheHistory() throws Exception {
        cartAnswers("WAITING_FOR_ACCEPT");
        send(admin, "215");

        mvc.perform(delete("/packcheck/carts").header("Authorization", "Bearer " + admin)
                        .contentType(MediaType.APPLICATION_JSON)
                        .content("{\"cartId\":\"" + cartId + "\"}"))
                .andExpect(status().isNoContent());

        assertFailed(FailureReason.CART_REMOVED);
        verifyCancels(1);
    }

    @Test
    void endedRequestsLeaveTheListAfter10MinutesAndTheDatabaseAfter30Days() throws Exception {
        saveEnded("T-old", Duration.ofDays(31));
        saveEnded("T-week", Duration.ofDays(7));
        saveEnded("T-11min", Duration.ofMinutes(11));
        saveEnded("T-9min", Duration.ofMinutes(9));

        list(admin).andExpect(jsonPath("$", hasSize(1)));

        watchdog.deleteOld();
        assertEquals(3, requests.count());
        assertTrue(requests.findByHotelIdAndTaskId(hotel.getHotelId(), "T-old").isEmpty());
    }

    // ------------------------------------------------------------------
    // Helpers
    // ------------------------------------------------------------------

    private ResultActions send(String login, String room) throws Exception {
        return mvc.perform(post("/packcheck/request").header("Authorization", "Bearer " + login)
                .contentType(MediaType.APPLICATION_JSON)
                .content("{\"cartId\":\"" + cartId + "\",\"requestedFloor\":2,\"requestedRoom\":\""
                        + room + "\",\"taskType\":\"CHECK_IN\"}"));
    }

    private ResultActions list(String login) throws Exception {
        return mvc.perform(get("/packcheck/requests").header("Authorization", "Bearer " + login))
                .andExpect(status().isOk());
    }

    private ResultActions end(String login, long id, String how) throws Exception {
        return mvc.perform(post("/packcheck/requests/" + id + "/" + how)
                .header("Authorization", "Bearer " + login));
    }

    /** The cart answers every task at once, from the broker's side. */
    private void cartAnswers(String taskStatus) throws Exception {
        doAnswer(invocation -> {
            message("status", "{\"taskStatus\":\"" + taskStatus + "\",\"taskId\":\""
                    + taskIdIn(invocation.getArgument(1)) + "\"}");
            return null;
        }).when(broker).publish(eq(topic("task")), anyString(), anyBoolean());
    }

    private void cartReports(String taskStatus) {
        message("status", "{\"taskStatus\":\"" + taskStatus + "\",\"taskId\":\"" + only().getTaskId() + "\"}");
    }

    private void cartReportsFault(String fault, String taskId) {
        message("status", "{\"taskStatus\":\"CART_REACHED_GUEST\",\"taskId\":\"" + taskId
                + "\",\"fault\":\"" + fault + "\"}");
    }

    private void cartIsIdle() {
        message("status", "{\"taskStatus\":\"IDLE\"}");
    }

    private void message(String channel, String payload) {
        cartSends.handle(topic(channel), payload, false);
    }

    private String topic(String channel) {
        return "packcheck/v1/cart/" + cartId + "/" + channel;
    }

    private static String taskIdIn(String payload) {
        return payload.replaceAll(".*\"taskId\":\"([^\"]+)\".*", "$1");
    }

    private CartRequest only() {
        List<CartRequest> all = requests.findAll();
        assertEquals(1, all.size());
        return all.get(0);
    }

    private void assertFailed(FailureReason reason) {
        assertEquals(RequestStatus.FAILED, only().getStatus());
        assertEquals(reason, only().getFailureReason());
    }

    private void verifyCancels(int count) {
        verify(broker, times(count)).publishAsync(
                eq(topic("task")), contains("\"action\":\"cancel\""), eq(false));
    }

    private CartRequest newRequest(String taskId) {
        return new CartRequest(hotel.getHotelId(), cartId, taskId, 2, "215", TaskType.CHECK_IN, Instant.now());
    }

    private void saveEnded(String taskId, Duration ago) {
        CartRequest request = newRequest(taskId);
        request.complete(Instant.now().minus(ago));
        store.save(request);
    }

    private Hotel saveHotel(String name) {
        Hotel saved = new Hotel();
        saved.setHotelName(name);
        saved.setCountry("India");
        saved.setState("Karnataka");
        saved.setCity("Belagavi");
        saved.setPostalCode("590001");
        saved.setNumberOfFloors(5);
        return hotels.save(saved);
    }

    private String saveAdmin(Hotel owner, String email) {
        Admin account = new Admin();
        account.setName("Admin");
        account.setEmail(email);
        account.setPassword("hashed");
        account.setHotel(owner);
        admins.save(account);
        return jwt.generateToken(email);
    }

    private String saveBellDesk(Hotel owner, String loginId) {
        BellboyHead account = new BellboyHead();
        account.setLoginId(loginId);
        account.setPassword("hashed");
        account.setHotel(owner);
        bellboyHeads.save(account);
        return jwt.generateToken(loginId);
    }
}
