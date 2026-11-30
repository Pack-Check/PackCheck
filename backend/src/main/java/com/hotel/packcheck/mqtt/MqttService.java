package com.hotel.packcheck.mqtt;

import com.hotel.packcheck.config.MqttConfig;
import com.hotel.packcheck.dto.CartStatusMessage;
import com.hotel.packcheck.entity.Cart;
import com.hotel.packcheck.enums.CartMode;
import com.hotel.packcheck.enums.TaskType;
import com.hotel.packcheck.repository.CartRepository;
import com.hotel.packcheck.service.CartFloorStateService;
import com.hotel.packcheck.service.FirebaseRealtimeService;
import com.hotel.packcheck.service.FloorConfigurationService;
import jakarta.annotation.PostConstruct;
import jakarta.annotation.PreDestroy;
import org.eclipse.paho.mqttv5.client.IMqttToken;
import org.eclipse.paho.mqttv5.client.MqttCallback;
import org.eclipse.paho.mqttv5.client.MqttClient;
import org.eclipse.paho.mqttv5.client.MqttConnectionOptions;
import org.eclipse.paho.mqttv5.client.MqttDisconnectResponse;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.eclipse.paho.mqttv5.common.MqttMessage;
import org.eclipse.paho.mqttv5.common.packet.MqttProperties;
import org.springframework.stereotype.Service;
import tools.jackson.core.JacksonException;
import tools.jackson.databind.ObjectMapper;

import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicLong;

@Service
public class MqttService implements MqttCallback {

    private final MqttConfig mqttConfig;
    private final CartRepository cartRepository;
    private final FloorConfigurationService floorConfigurationService;
    private final ObjectMapper objectMapper;
    private final CartFloorStateService cartFloorStateService;
    private final FirebaseRealtimeService firebaseRealtimeService;

    private MqttClient mqttClient;

    private static final int DEFAULT_MAX_RETRY_ATTEMPTS = 3;
    private static final long DEFAULT_RETRY_DELAY_SECONDS = 2L;

    private final SubscriptionRetryScheduler retryScheduler;
    private final Map<String, TopicRetryState> retryStates =
            new ConcurrentHashMap<>();
    private final AtomicLong reconnectGeneration = new AtomicLong(0L);
    private final Object subscriptionLock = new Object();
    private boolean shuttingDown;

    private volatile int maxRetryAttempts = DEFAULT_MAX_RETRY_ATTEMPTS;
    private volatile long retryDelaySeconds = DEFAULT_RETRY_DELAY_SECONDS;

    public MqttService(
            MqttConfig mqttConfig,
            FloorConfigurationService floorConfigurationService,
            ObjectMapper objectMapper,
            FirebaseRealtimeService firebaseRealtimeService,
            CartFloorStateService cartFloorStateService,
            CartRepository cartRepository) {

        this(
                mqttConfig,
                floorConfigurationService,
                objectMapper,
                firebaseRealtimeService,
                cartFloorStateService,
                cartRepository,
                new ExecutorRetryScheduler()
        );
    }

    MqttService(
            MqttConfig mqttConfig,
            FloorConfigurationService floorConfigurationService,
            ObjectMapper objectMapper,
            FirebaseRealtimeService firebaseRealtimeService,
            CartFloorStateService cartFloorStateService,
            CartRepository cartRepository,
            SubscriptionRetryScheduler retryScheduler) {

        this.mqttConfig = mqttConfig;
        this.floorConfigurationService = floorConfigurationService;
        this.objectMapper = objectMapper;
        this.firebaseRealtimeService = firebaseRealtimeService;
        this.cartFloorStateService = cartFloorStateService;
        this.cartRepository = cartRepository;
        this.retryScheduler = retryScheduler;
    }

    @PostConstruct
    public void connect() {

        try {

            String serverUri =
                    "ssl://" +
                            mqttConfig.getBroker() +
                            ":" +
                            mqttConfig.getPort();

            mqttClient = new MqttClient(
                    serverUri,
                    mqttConfig.getClientId()
            );

            mqttClient.setCallback(this);

            MqttConnectionOptions options =
                    new MqttConnectionOptions();

            options.setUserName(
                    mqttConfig.getUsername()
            );

            options.setPassword(
                    mqttConfig.getPassword()
                            .getBytes(StandardCharsets.UTF_8)
            );

            options.setAutomaticReconnect(true);
            options.setCleanStart(true);

            mqttClient.connect(options);

            System.out.println(
                    "Connected to HiveMQ successfully."
            );

            subscribeToTopics();

        } catch (Exception e) {

            System.err.println(
                    "MQTT initialization failed: " +
                            e.getMessage()
            );

            throw new IllegalStateException(
                    "Unable to initialize MQTT client",
                    e
            );
        }
    }

    private void subscribeToTopics() throws MqttException {

        for (String topic : requiredTopics()) {

            mqttClient.subscribe(topic, 1);
        }

        System.out.println(
                "Subscribed to PackCheck MQTT topics."
        );
    }

    private List<String> requiredTopics() {

        return List.of(
                mqttConfig.getTopics().getStatus(),
                mqttConfig.getTopics().getTask(),
                mqttConfig.getTopics().getFloor(),
                mqttConfig.getTopics().getMode()
        );
    }

    @Override
    public void messageArrived(
            String topic,
            MqttMessage message) {

        String payload =
                new String(
                        message.getPayload(),
                        StandardCharsets.UTF_8
                );

        System.out.println("MQTT MESSAGE RECEIVED");
        System.out.println("Topic: " + topic);
        System.out.println("Payload: " + payload);

        if (!topic.matches(
                "packcheck/v1/cart/[^/]+/status")) {

            return;
        }

        try {

            String[] topicParts =
                    topic.split("/");

            String cartId =
                    topicParts[3];

            Cart cart =
                    cartRepository
                            .findByCanonicalCartId(cartId.trim().toUpperCase(Locale.ROOT))
                            .orElseThrow(() ->
                                    new IllegalArgumentException(
                                            "Cart not found: " + cartId
                                    )
                            );

            Long hotelId =
                    cart.getHotel().getHotelId();

            CartStatusMessage status =
                    objectMapper.readValue(
                            payload,
                            CartStatusMessage.class
                    );

            Integer floor =
                    floorConfigurationService
                            .getFloorFromScannedBssids(
                                    hotelId,
                                    status.getBssids()
                            );

            if (floor == null) {
                floor = cartFloorStateService.getLastKnownFloor(cartId);
            }

            if (cartFloorStateService.hasFloorChanged(
                    cartId,
                    floor)) {

                publishFloorUpdate(
                        cartId,
                        floor
                );
            }

            System.out.println(
                    "Cart ID: " + cartId
            );

            System.out.println(
                    "Resolved Floor: " + floor
            );

            System.out.println(
                    "Task Status: " +
                            status.getTaskStatus()
            );

            System.out.println(
                    "Occupancy: " +
                            status.getOccupancy()
            );

            System.out.println(
                    "Motion: " +
                            status.getMotion()
            );

            System.out.println(
                    "Battery: " +
                            status.getBattery()
            );

            Map<String, Object> firebaseStatus =
                    new HashMap<>();

            firebaseStatus.put(
                    "cartId",
                    cartId
            );

            if (floor != null) {
                firebaseStatus.put(
                        "floor",
                        floor
                );
            }

            firebaseStatus.put(
                    "taskStatus",
                    status.getTaskStatus()
            );

            firebaseStatus.put(
                    "occupancy",
                    status.getOccupancy()
            );

            firebaseStatus.put(
                    "motion",
                    status.getMotion()
            );

            firebaseStatus.put(
                    "battery",
                    status.getBattery()
            );

            firebaseStatus.put(
                    "updatedAt",
                    System.currentTimeMillis()
            );

            firebaseRealtimeService.updateCartStatus(
                    cartId,
                    firebaseStatus
            );

            System.out.println(
                    "FIREBASE CART STATUS UPDATE REQUESTED"
            );

            System.out.println(
                    "Cart ID: " + cartId
            );

            System.out.println(
                    "Firebase Path: cartStatus/" + cartId
            );

        } catch (Exception e) {

            System.err.println(
                    "Failed to process cart status: "
                            + e.getMessage()
            );
        }
    }

    @Override
    public void disconnected(
            MqttDisconnectResponse disconnectResponse) {

        System.out.println(
                "MQTT disconnected."
        );
    }

    @Override
    public void mqttErrorOccurred(
            MqttException exception) {

        System.err.println(
                "MQTT error: " +
                        exception.getMessage()
        );
    }

    @Override
    public void deliveryComplete(
            IMqttToken token) {

        // No outgoing messages yet.
    }

    @Override
    public void connectComplete(
            boolean reconnect,
            String serverURI) {

        if (reconnect) {

            System.out.println(
                    "MQTT reconnected."
            );

            restoreSubscriptionsAfterReconnect();

        } else {

            System.out.println(
                    "MQTT connection established."
            );
        }
    }

    private void restoreSubscriptionsAfterReconnect() {

        synchronized (subscriptionLock) {

            if (shuttingDown) {

                return;
            }

            cancelPendingRetries();

            long generation = reconnectGeneration.incrementAndGet();

            for (String topic : requiredTopics()) {

                subscribeTopic(topic, generation);
            }
        }
    }

    private void cancelPendingRetries() {

        for (TopicRetryState state : retryStates.values()) {

            Future<?> pending = state.pendingRetry;

            if (pending != null) {

                pending.cancel(false);
            }
        }

        retryStates.clear();
    }

    private void subscribeTopic(String topic, long generation) {

        synchronized (subscriptionLock) {

            if (shuttingDown || generation != reconnectGeneration.get()) {

                return;
            }

            try {

                mqttClient.subscribe(topic, 1);

                retryStates.remove(topic);

            } catch (MqttException exception) {

                handleSubscriptionFailure(topic, generation, exception);
            }
        }
    }

    private void handleSubscriptionFailure(
            String topic,
            long generation,
            MqttException exception) {

        System.err.println(
                "Failed to subscribe to MQTT topic '"
                        + topic
                        + "' after reconnect: "
                        + exception.getMessage()
        );

        if (generation != reconnectGeneration.get()) {

            return;
        }

        TopicRetryState state =
                retryStates.computeIfAbsent(
                        topic,
                        key -> new TopicRetryState()
                );

        int failures = state.failures.incrementAndGet();

        if (failures >= maxRetryAttempts) {

            System.err.println(
                    "Giving up restoring MQTT subscription for topic '"
                            + topic
                            + "' after "
                            + failures
                            + " failed attempts."
            );

            state.pendingRetry = null;

            return;
        }

        Future<?> pending =
                retryScheduler.schedule(
                        () -> subscribeTopic(topic, generation),
                        retryDelaySeconds
                );

        state.pendingRetry = pending;
    }

    @PreDestroy
    public void shutdown() {

        synchronized (subscriptionLock) {

            shuttingDown = true;

            cancelPendingRetries();

            retryScheduler.shutdownNow();
        }
    }

    private static final class TopicRetryState {

        private final AtomicInteger failures = new AtomicInteger(0);

        private volatile Future<?> pendingRetry;
    }

    interface SubscriptionRetryScheduler {

        Future<?> schedule(Runnable task, long delaySeconds);

        void shutdownNow();
    }

    private static final class ExecutorRetryScheduler
            implements SubscriptionRetryScheduler {

        private final ScheduledExecutorService delegate =
                Executors.newSingleThreadScheduledExecutor(runnable -> {
                    Thread thread =
                            new Thread(runnable, "mqtt-subscription-retry");
                    thread.setDaemon(true);
                    return thread;
                });

        @Override
        public Future<?> schedule(Runnable task, long delaySeconds) {

            return delegate.schedule(
                    task,
                    delaySeconds,
                    TimeUnit.SECONDS
            );
        }

        @Override
        public void shutdownNow() {

            delegate.shutdownNow();
        }
    }

    @Override
    public void authPacketArrived(
            int reasonCode,
            MqttProperties properties) {

        // Authentication packet handling
        // is not required for the current implementation.
    }

    String buildTaskRequestPayload(
            int requestedFloor,
            String requestedRoom,
            TaskType taskType) throws JacksonException {

        if (taskType == null) {
            throw new IllegalArgumentException("taskType must not be null");
        }

        Map<String, Object> payloadMap =
                new LinkedHashMap<>();

        payloadMap.put(
                "requestedFloor",
                requestedFloor
        );

        payloadMap.put(
                "requestedRoom",
                String.valueOf(requestedRoom)
        );

        payloadMap.put(
                "taskType",
                taskType.name()
        );

        return objectMapper.writeValueAsString(
                payloadMap
        );
    }

    public void publishTaskRequest(
            String cartId,
            int requestedFloor,
            String requestedRoom,
            TaskType taskType) {

        String topic =
                "packcheck/v1/cart/" +
                        cartId +
                        "/task";

        String payload;

        try {

            payload =
                    buildTaskRequestPayload(
                            requestedFloor,
                            requestedRoom,
                            taskType
                    );

            MqttMessage message =
                    new MqttMessage(
                            payload.getBytes(
                                    StandardCharsets.UTF_8
                            )
                    );

            message.setQos(1);

            mqttClient.publish(
                    topic,
                    message
            );

            System.out.println(
                    "TASK REQUEST PUBLISHED"
            );

            System.out.println(
                    "Topic: " + topic
            );

            System.out.println(
                    "Payload: " + payload
            );

        } catch (JacksonException | MqttException e) {

            System.err.println(
                    "Failed to publish task request: "
                            + e.getMessage()
            );

            throw new IllegalStateException(
                    "Unable to send task request to cart",
                    e
            );
        }
    }

    public void publishFloorUpdate(
            String cartId,
            int floor) {

        String topic =
                "packcheck/v1/cart/" +
                        cartId +
                        "/floor";

        String payload =
                """
                {
                    "floor": %d
                }
                """.formatted(
                        floor
                );

        try {

            MqttMessage message =
                    new MqttMessage(
                            payload.getBytes(
                                    StandardCharsets.UTF_8
                            )
                    );

            message.setQos(1);

            mqttClient.publish(
                    topic,
                    message
            );

            System.out.println(
                    "FLOOR UPDATE PUBLISHED"
            );

            System.out.println(
                    "Topic: " + topic
            );

            System.out.println(
                    "Payload: " + payload
            );

        } catch (MqttException e) {

            System.err.println(
                    "Failed to publish floor update: "
                            + e.getMessage()
            );

            throw new IllegalStateException(
                    "Unable to send floor update to cart",
                    e
            );
        }
    }

    public void publishModeUpdate(
            String cartId,
            CartMode mode) {

        String topic =
                "packcheck/v1/cart/" +
                        cartId +
                        "/mode";

        String payload =
                """
                {
                    "mode": "%s"
                }
                """.formatted(
                        mode.name()
                );

        try {

            MqttMessage message =
                    new MqttMessage(
                            payload.getBytes(
                                    StandardCharsets.UTF_8
                            )
                    );

            message.setQos(1);

            mqttClient.publish(
                    topic,
                    message
            );

            System.out.println(
                    "MODE UPDATE PUBLISHED"
            );

            System.out.println(
                    "Topic: " + topic
            );

            System.out.println(
                    "Payload: " + payload
            );

        } catch (MqttException e) {

            System.err.println(
                    "Failed to publish mode update: "
                            + e.getMessage()
            );

            throw new IllegalStateException(
                    "Unable to send mode update to cart",
                    e
            );
        }
    }
}
