package com.hotel.packcheck.telemetry.mqtt;

import com.hotel.packcheck.common.config.MqttConfig;
import org.eclipse.paho.mqttv5.client.IMqttToken;
import org.eclipse.paho.mqttv5.client.MqttActionListener;
import org.eclipse.paho.mqttv5.client.MqttAsyncClient;
import org.eclipse.paho.mqttv5.client.MqttConnectionOptions;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.eclipse.paho.mqttv5.common.MqttMessage;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.mockito.ArgumentCaptor;

import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;

import static org.junit.jupiter.api.Assertions.assertDoesNotThrow;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyInt;
import static org.mockito.ArgumentMatchers.anyLong;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.clearInvocations;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;

class MqttConnectionTest {

    private static final String STATUS = "packcheck/v1/cart/+/status";
    private static final String ONLINE = "packcheck/v1/cart/+/online";
    private static final String OTA_STATE = "packcheck/v1/cart/+/ota/state";
    private static final int NOT_AUTHORIZED = 0x87;
    private static final int NO_MATCHING_SUBSCRIBERS = 0x10;

    private MqttAsyncClient client;
    private ManualScheduler scheduler;
    private MqttConnection connection;

    @BeforeEach
    void setUp() throws Exception {
        MqttConfig config = new MqttConfig();
        config.setBroker("broker");
        config.setPort(8883);
        config.setUsername("user");
        config.setPassword("secret");
        config.setClientId("packcheck-test");

        client = mock(MqttAsyncClient.class);
        IMqttToken done = token();
        when(client.connect(any(MqttConnectionOptions.class))).thenReturn(done);
        when(client.subscribe(anyString(), anyInt())).thenReturn(done);
        when(client.publish(anyString(), any(MqttMessage.class))).thenReturn(done);
        when(client.disconnect(anyLong())).thenReturn(done);

        scheduler = new ManualScheduler();
        connection = new MqttConnection(config, (serverUri, clientId) -> {
            assertEquals("ssl://broker:8883", serverUri);
            assertEquals("packcheck-test", clientId);
            return client;
        }, scheduler);
    }

    @Test
    void startKeepsTheSessionAndSubscribesToCartTopicsOnly() throws Exception {
        connection.start();

        ArgumentCaptor<MqttConnectionOptions> options =
                ArgumentCaptor.forClass(MqttConnectionOptions.class);
        verify(client).connect(options.capture());
        assertFalse(options.getValue().isCleanStart());
        assertEquals(3600L, options.getValue().getSessionExpiryInterval());
        assertTrue(options.getValue().isAutomaticReconnect());

        verify(client).subscribe(STATUS, 1);
        verify(client).subscribe(ONLINE, 1);
        verify(client).subscribe(OTA_STATE, 1);
        verify(client, times(3)).subscribe(anyString(), anyInt());
        assertTrue(connection.isRunning());
    }

    @Test
    void startFailsWhenTheBrokerRefusesASubscription() throws Exception {
        IMqttToken refused = token(NOT_AUTHORIZED);
        when(client.subscribe(ONLINE, 1)).thenReturn(refused);

        IllegalStateException exception =
                assertThrows(IllegalStateException.class, () -> connection.start());

        assertTrue(exception.getCause().getCause().getMessage().contains(ONLINE));
        assertFalse(connection.isRunning());
        verify(client).close(true);
    }

    @Test
    void firstConnectDoesNotSubscribeTwice() {
        connection.start();
        connection.connectComplete(false, "ssl://broker:8883");

        assertEquals(0, scheduler.pending());
    }

    @Test
    void reconnectSubscribesAgainOutsideTheCallback() throws Exception {
        startAndForgetCalls();

        connection.connectComplete(true, "ssl://broker:8883");
        verify(client, never()).subscribe(anyString(), anyInt());

        scheduler.runPending();
        verify(client, times(3)).subscribe(anyString(), anyInt());
        assertEquals(0, scheduler.pending());
    }

    @Test
    void oneFailingTopicIsRetriedWithoutSkippingTheOthers() throws Exception {
        startAndForgetCalls();
        IMqttToken done = token();
        when(client.subscribe(STATUS, 1))
                .thenThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .thenReturn(done);

        connection.connectComplete(true, "ssl://broker:8883");
        scheduler.runPending();
        verify(client).subscribe(ONLINE, 1);
        verify(client).subscribe(OTA_STATE, 1);
        assertEquals(1, scheduler.pending());

        scheduler.runPending();
        verify(client, times(2)).subscribe(STATUS, 1);
        assertEquals(0, scheduler.pending());
    }

    @Test
    void subscribingIsNeverGivenUpWhileConnected() throws Exception {
        startAndForgetCalls();
        IMqttToken refused = token(NOT_AUTHORIZED);
        when(client.subscribe(STATUS, 1)).thenReturn(refused);

        connection.connectComplete(true, "ssl://broker:8883");
        for (int i = 0; i < 10; i++) {
            scheduler.runPending();
        }

        verify(client, times(10)).subscribe(STATUS, 1);
        assertEquals(1, scheduler.pending());
    }

    @Test
    void waitsLongerBetweenRetriesUpToAMinute() {
        assertEquals(2L, MqttConnection.retryDelaySeconds(1));
        assertEquals(4L, MqttConnection.retryDelaySeconds(2));
        assertEquals(32L, MqttConnection.retryDelaySeconds(5));
        assertEquals(60L, MqttConnection.retryDelaySeconds(6));
        assertEquals(60L, MqttConnection.retryDelaySeconds(1_000_000));
    }

    @Test
    void newReconnectCancelsRetriesOfTheOldOne() throws Exception {
        startAndForgetCalls();
        when(client.subscribe(STATUS, 1))
                .thenThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION));

        connection.connectComplete(true, "ssl://broker:8883");
        scheduler.runPending();                                  // attempt 1, retry waiting
        connection.connectComplete(true, "ssl://broker:8883");
        scheduler.runPending();                                  // stale retry + new attempt 1

        verify(client, times(2)).subscribe(STATUS, 1);
        assertEquals(1, scheduler.pending());
    }

    @Test
    void stopDisconnectsAndCancelsRetries() throws Exception {
        connection.start();
        when(client.isConnected()).thenReturn(true);
        connection.connectComplete(true, "ssl://broker:8883");
        clearInvocations(client);

        connection.stop();
        scheduler.runPending();

        verify(client).disconnect(anyLong());
        verify(client, never()).subscribe(anyString(), anyInt());
        assertTrue(scheduler.shutDown);
        assertFalse(connection.isRunning());
    }

    @Test
    void publishSetsRetainAndQosAndReportsABrokerRefusal() throws Exception {
        connection.start();

        connection.publish("topic", "{}", true);
        ArgumentCaptor<MqttMessage> message = ArgumentCaptor.forClass(MqttMessage.class);
        verify(client).publish(eq("topic"), message.capture());
        assertTrue(message.getValue().isRetained());
        assertEquals(1, message.getValue().getQos());

        // The cart being offline is not an error of the publish
        IMqttToken noSubscribers = token(NO_MATCHING_SUBSCRIBERS);
        when(client.publish(anyString(), any(MqttMessage.class))).thenReturn(noSubscribers);
        assertDoesNotThrow(() -> connection.publish("topic", "{}", false));

        IMqttToken refused = token(NOT_AUTHORIZED);
        when(client.publish(anyString(), any(MqttMessage.class))).thenReturn(refused);
        assertThrows(MqttException.class, () -> connection.publish("topic", "{}", false));
    }

    @Test
    void publishAsyncNeverThrows() throws Exception {
        assertDoesNotThrow(() -> connection.publishAsync("topic", "{}", true)); // not connected

        connection.start();
        when(client.publish(anyString(), any(MqttMessage.class), any(), any(MqttActionListener.class)))
                .thenThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION));
        assertDoesNotThrow(() -> connection.publishAsync("topic", "{}", true));
    }

    @Test
    void passesMessagesOnAndSurvivesAFailingHandler() {
        List<String> received = new ArrayList<>();
        connection.setMessageHandler((topic, payload, retained) ->
                received.add(topic + "|" + payload + "|" + retained));

        MqttMessage replay = new MqttMessage("hello".getBytes(StandardCharsets.UTF_8));
        replay.setRetained(true);
        connection.messageArrived("topic", replay);
        assertEquals(List.of("topic|hello|true"), received);

        connection.setMessageHandler((topic, payload, retained) -> {
            throw new IllegalStateException("database is down");
        });
        assertDoesNotThrow(() -> connection.messageArrived("topic", replay));
    }

    private void startAndForgetCalls() {
        connection.start();
        clearInvocations(client);
    }

    private static IMqttToken token(int... reasonCodes) {
        IMqttToken token = mock(IMqttToken.class);
        when(token.getReasonCodes()).thenReturn(reasonCodes);
        return token;
    }

    private static final class ManualScheduler implements MqttConnection.Scheduler {

        private final Deque<Runnable> tasks = new ArrayDeque<>();
        private boolean shutDown;

        @Override
        public void schedule(Runnable task, long delaySeconds) {
            tasks.add(task);
        }

        @Override
        public void shutdown() {
            shutDown = true;
        }

        int pending() {
            return tasks.size();
        }

        /** Runs what is waiting now, not what those tasks schedule. */
        void runPending() {
            for (int remaining = tasks.size(); remaining > 0; remaining--) {
                tasks.remove().run();
            }
        }
    }
}
