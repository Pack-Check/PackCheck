package com.hotel.packcheck.telemetry.mqtt;

import com.hotel.packcheck.common.config.MqttConfig;
import org.eclipse.paho.mqttv5.client.IMqttToken;
import org.eclipse.paho.mqttv5.client.MqttActionListener;
import org.eclipse.paho.mqttv5.client.MqttAsyncClient;
import org.eclipse.paho.mqttv5.client.MqttCallback;
import org.eclipse.paho.mqttv5.client.MqttClientException;
import org.eclipse.paho.mqttv5.client.MqttConnectionOptions;
import org.eclipse.paho.mqttv5.client.MqttDisconnectResponse;
import org.eclipse.paho.mqttv5.client.persist.MemoryPersistence;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.eclipse.paho.mqttv5.common.MqttMessage;
import org.eclipse.paho.mqttv5.common.packet.MqttProperties;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.context.SmartLifecycle;
import org.springframework.stereotype.Component;

import java.nio.charset.StandardCharsets;
import java.util.concurrent.Executors;
import java.util.concurrent.RejectedExecutionException;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicLong;

/**
 * The connection to the MQTT broker: connect, subscribe, publish, receive.
 * It knows nothing about carts or tasks.
 *
 * <p>The broker keeps the backend's session for {@link #SESSION_EXPIRY_SECONDS},
 * so cart messages sent during a short restart or network drop are delivered
 * afterwards. This needs a fixed client ID that only one running backend uses.
 */
@Component
public class MqttConnection implements MqttCallback, SmartLifecycle {

    private static final Logger log = LoggerFactory.getLogger(MqttConnection.class);

    static final long SESSION_EXPIRY_SECONDS = 3600L;
    private static final long FIRST_SUBSCRIBE_RETRY_SECONDS = 2L;
    private static final long MAX_SUBSCRIBE_RETRY_SECONDS = 60L;

    private static final int QOS = 1;
    private static final int FIRST_ERROR_REASON_CODE = 0x80;
    private static final long CONNECT_TIMEOUT_MS = 30_000L;
    private static final long SUBSCRIBE_TIMEOUT_MS = 10_000L;
    private static final long PUBLISH_TIMEOUT_MS = 5_000L;
    private static final long DISCONNECT_QUIESCE_MS = 1_000L;
    private static final long DISCONNECT_TIMEOUT_MS = 5_000L;

    /** Receives every message from the subscribed topics, one at a time. */
    @FunctionalInterface
    public interface MessageHandler {
        /**
         * @param retained true when the broker replayed a stored message
         *                 after a subscribe, false for a live message
         */
        void handle(String topic, String payload, boolean retained);
    }

    @FunctionalInterface
    interface ClientFactory {
        MqttAsyncClient create(String serverUri, String clientId) throws MqttException;
    }

    /** Runs subscription work outside the MQTT client's own threads. */
    interface Scheduler {
        void schedule(Runnable task, long delaySeconds);

        void shutdown();
    }

    private final MqttConfig config;
    private final ClientFactory clientFactory;
    private final Scheduler scheduler;
    private final AtomicLong connectionNumber = new AtomicLong();

    private volatile MessageHandler messageHandler;
    private volatile MqttAsyncClient client;
    private volatile boolean running;

    @Autowired
    public MqttConnection(MqttConfig config) {
        this(
                config,
                (serverUri, clientId) ->
                        new MqttAsyncClient(serverUri, clientId, new MemoryPersistence()),
                new SingleThreadScheduler()
        );
    }

    MqttConnection(MqttConfig config, ClientFactory clientFactory, Scheduler scheduler) {
        this.config = config;
        this.clientFactory = clientFactory;
        this.scheduler = scheduler;
    }

    public void setMessageHandler(MessageHandler messageHandler) {
        this.messageHandler = messageHandler;
    }

    // ---------------------------------------------------------------------
    // Start and stop (called by Spring)
    // ---------------------------------------------------------------------

    /** Starts before the web server and stops after it. */
    @Override
    public int getPhase() {
        return 0;
    }

    @Override
    public void start() {
        String serverUri = "ssl://" + config.getBroker() + ":" + config.getPort();

        try {
            client = clientFactory.create(serverUri, config.getClientId());
            client.setCallback(this);

            IMqttToken connected = client.connect(connectionOptions());
            connected.waitForCompletion(CONNECT_TIMEOUT_MS);
            log.info("Connected to MQTT broker {} (session present: {}, session kept for: {} s).",
                    serverUri, connected.getSessionPresent(), grantedSessionExpiry(connected));

            for (String topic : CartTopic.subscriptions()) {
                subscribe(topic);
            }
            log.info("Subscribed to {}.", CartTopic.subscriptions());

            running = true;

        } catch (MqttException exception) {
            log.error("MQTT initialization failed: {}", exception.toString());
            closeClient();
            throw new IllegalStateException("Unable to initialize MQTT client", exception);
        }
    }

    @Override
    public void stop() {
        running = false;
        connectionNumber.incrementAndGet();
        scheduler.shutdown();

        MqttAsyncClient current = client;
        if (current != null && current.isConnected()) {
            try {
                // The session expiry is not changed here, so the broker keeps the session.
                current.disconnect(DISCONNECT_QUIESCE_MS).waitForCompletion(DISCONNECT_TIMEOUT_MS);
            } catch (MqttException exception) {
                log.warn("MQTT disconnect was not clean: {}", exception.toString());
            }
        }
        closeClient();
    }

    @Override
    public boolean isRunning() {
        return running;
    }

    MqttConnectionOptions connectionOptions() {
        MqttConnectionOptions options = new MqttConnectionOptions();
        options.setUserName(config.getUsername());
        options.setPassword(config.getPassword().getBytes(StandardCharsets.UTF_8));
        options.setAutomaticReconnect(true);
        options.setCleanStart(false);
        options.setSessionExpiryInterval(SESSION_EXPIRY_SECONDS);
        return options;
    }

    /** MQTT 5: the broker only reports a value when it differs from the requested one. */
    private static long grantedSessionExpiry(IMqttToken connected) {
        MqttProperties properties = connected.getResponseProperties();
        return properties == null || properties.getSessionExpiryInterval() == null
                ? SESSION_EXPIRY_SECONDS
                : properties.getSessionExpiryInterval();
    }

    private void closeClient() {
        MqttAsyncClient current = client;
        client = null;
        if (current == null) {
            return;
        }
        try {
            current.close(true);
        } catch (MqttException exception) {
            log.debug("MQTT client close failed: {}", exception.toString());
        }
    }

    // ---------------------------------------------------------------------
    // Publish
    // ---------------------------------------------------------------------

    /**
     * Publishes and waits until the broker has the message.
     * Must not be called from a {@link MessageHandler}: use {@link #publishAsync}.
     */
    public void publish(String topic, String payload, boolean retained) throws MqttException {
        IMqttToken sent = connectedClient().publish(topic, message(payload, retained));
        sent.waitForCompletion(PUBLISH_TIMEOUT_MS);
        requireSuccess(sent, "publish to " + topic);
    }

    /** Publishes without waiting. A failure is only logged. */
    public void publishAsync(String topic, String payload, boolean retained) {
        try {
            connectedClient().publish(topic, message(payload, retained), null, new MqttActionListener() {
                @Override
                public void onSuccess(IMqttToken token) {
                    log.debug("MQTT message delivered to the broker on {}.", topic);
                }

                @Override
                public void onFailure(IMqttToken token, Throwable exception) {
                    log.warn("MQTT publish on {} failed: {}", topic,
                            String.valueOf(exception));
                }
            });
        } catch (MqttException exception) {
            log.warn("MQTT publish on {} failed: {}", topic, exception.toString());
        }
    }

    private MqttAsyncClient connectedClient() throws MqttException {
        MqttAsyncClient current = client;
        if (current == null) {
            throw new MqttException(MqttClientException.REASON_CODE_CLIENT_NOT_CONNECTED);
        }
        return current;
    }

    private static MqttMessage message(String payload, boolean retained) {
        MqttMessage message = new MqttMessage(payload.getBytes(StandardCharsets.UTF_8));
        message.setQos(QOS);
        message.setRetained(retained);
        return message;
    }

    // ---------------------------------------------------------------------
    // Subscribe
    // ---------------------------------------------------------------------

    private void subscribe(String topic) throws MqttException {
        IMqttToken subscribed = connectedClient().subscribe(topic, QOS);
        subscribed.waitForCompletion(SUBSCRIBE_TIMEOUT_MS);
        requireSuccess(subscribed, "subscribe to " + topic);
    }

    private void subscribeOrRetry(String topic, long connection, int attempt) {
        if (connection != connectionNumber.get()) {
            return; // a newer connection (or shutdown) took over
        }

        try {
            subscribe(topic);
            log.info("Subscribed to {}.", topic);
        } catch (MqttException exception) {
            if (connection != connectionNumber.get()) {
                return;
            }
            // Never give up: without its subscriptions the backend hears no cart
            long delaySeconds = retryDelaySeconds(attempt);
            log.warn("Subscribing to MQTT topic '{}' failed (attempt {}), next try in {} s: {}",
                    topic, attempt, delaySeconds, exception.toString());
            schedule(() -> subscribeOrRetry(topic, connection, attempt + 1), delaySeconds);
        }
    }

    /** 2, 4, 8, 16, 32, then 60 seconds. */
    static long retryDelaySeconds(int attempt) {
        int doublings = Math.min(attempt - 1, 5);
        return Math.min(FIRST_SUBSCRIBE_RETRY_SECONDS << doublings, MAX_SUBSCRIBE_RETRY_SECONDS);
    }

    private void schedule(Runnable task, long delaySeconds) {
        try {
            scheduler.schedule(task, delaySeconds);
        } catch (RejectedExecutionException exception) {
            log.debug("MQTT subscription work skipped: the backend is shutting down.");
        }
    }

    /** The broker can answer with an error code (for example: not authorized). */
    private static void requireSuccess(IMqttToken token, String action) throws MqttException {
        int[] reasonCodes = token.getReasonCodes();
        if (reasonCodes == null) {
            return;
        }
        for (int reasonCode : reasonCodes) {
            if (reasonCode >= FIRST_ERROR_REASON_CODE) {
                throw new MqttException(new IllegalStateException(
                        "Broker refused to " + action
                                + " (reason code 0x" + Integer.toHexString(reasonCode) + ")"));
            }
        }
    }

    // ---------------------------------------------------------------------
    // Callbacks from the MQTT client (its own threads: never wait in here)
    // ---------------------------------------------------------------------

    @Override
    public void connectComplete(boolean reconnect, String serverUri) {
        if (!reconnect) {
            return; // start() subscribes after the first connect
        }
        log.info("MQTT reconnected.");
        long connection = connectionNumber.incrementAndGet();
        schedule(() -> {
            for (String topic : CartTopic.subscriptions()) {
                subscribeOrRetry(topic, connection, 1);
            }
        }, 0L);
    }

    @Override
    public void messageArrived(String topic, MqttMessage message) {
        MessageHandler handler = messageHandler;
        if (handler == null || message == null || message.getPayload() == null) {
            log.warn("Ignored MQTT message on {}.", topic);
            return;
        }

        String payload = new String(message.getPayload(), StandardCharsets.UTF_8);
        log.debug("MQTT message on {} (retained: {}): {}", topic, message.isRetained(), payload);

        try {
            handler.handle(topic, payload, message.isRetained());
        } catch (RuntimeException exception) {
            // An exception thrown here would make the client drop the connection.
            log.error("MQTT message on {} could not be processed.", topic, exception);
        }
    }

    @Override
    public void disconnected(MqttDisconnectResponse response) {
        log.warn("MQTT disconnected: {}", response);
    }

    @Override
    public void mqttErrorOccurred(MqttException exception) {
        log.error("MQTT error: {}", exception.toString());
    }

    @Override
    public void deliveryComplete(IMqttToken token) {
        // publish() and publishAsync() follow their own tokens.
    }

    @Override
    public void authPacketArrived(int reasonCode, MqttProperties properties) {
        // Enhanced authentication is not used.
    }

    private static final class SingleThreadScheduler implements Scheduler {

        private final ScheduledExecutorService executor =
                Executors.newSingleThreadScheduledExecutor(runnable -> {
                    Thread thread = new Thread(runnable, "mqtt-subscriptions");
                    thread.setDaemon(true);
                    return thread;
                });

        @Override
        public void schedule(Runnable task, long delaySeconds) {
            executor.schedule(task, delaySeconds, TimeUnit.SECONDS);
        }

        @Override
        public void shutdown() {
            executor.shutdownNow();
        }
    }
}
