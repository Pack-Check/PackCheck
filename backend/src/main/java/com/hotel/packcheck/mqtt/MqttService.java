package com.hotel.packcheck.mqtt;

import com.hotel.packcheck.config.MqttConfig;
import com.hotel.packcheck.dto.CartStatusMessage;
import com.hotel.packcheck.dto.CartWebSocketStatus;
import com.hotel.packcheck.entity.Cart;
import com.hotel.packcheck.enums.CartMode;
import com.hotel.packcheck.enums.TaskType;
import com.hotel.packcheck.exception.TaskRejectedException;
import com.hotel.packcheck.repository.CartRepository;
import com.hotel.packcheck.service.CartFloorStateService;
import com.hotel.packcheck.service.CartWebSocketService;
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
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.stereotype.Service;
import tools.jackson.core.JacksonException;
import tools.jackson.databind.ObjectMapper;

import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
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
    private final CartWebSocketService cartWebSocketService;

    private MqttClient mqttClient;

    public static final int MAX_TASK_ID_LENGTH = 39;
    private static final long DEFAULT_TASK_ACK_TIMEOUT_MS = 3000L;
    private static final int DEFAULT_MAX_RETRY_ATTEMPTS = 3;
    private static final long DEFAULT_RETRY_DELAY_SECONDS = 2L;

    private final Map<TaskAckKey, CompletableFuture<TaskAckResult>> pendingTaskAcks =
            new ConcurrentHashMap<>();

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
                null,
                new ExecutorRetryScheduler()
        );
    }

    @Autowired
    public MqttService(
            MqttConfig mqttConfig,
            FloorConfigurationService floorConfigurationService,
            ObjectMapper objectMapper,
            FirebaseRealtimeService firebaseRealtimeService,
            CartFloorStateService cartFloorStateService,
            CartRepository cartRepository,
            CartWebSocketService cartWebSocketService) {

        this(
                mqttConfig,
                floorConfigurationService,
                objectMapper,
                firebaseRealtimeService,
                cartFloorStateService,
                cartRepository,
                cartWebSocketService,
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

        this(
                mqttConfig,
                floorConfigurationService,
                objectMapper,
                firebaseRealtimeService,
                cartFloorStateService,
                cartRepository,
                null,
                retryScheduler
        );
    }

    private MqttService(
            MqttConfig mqttConfig,
            FloorConfigurationService floorConfigurationService,
            ObjectMapper objectMapper,
            FirebaseRealtimeService firebaseRealtimeService,
            CartFloorStateService cartFloorStateService,
            CartRepository cartRepository,
            CartWebSocketService cartWebSocketService,
            SubscriptionRetryScheduler retryScheduler) {

        this.mqttConfig = mqttConfig;
        this.floorConfigurationService = floorConfigurationService;
        this.objectMapper = objectMapper;
        this.firebaseRealtimeService = firebaseRealtimeService;
        this.cartFloorStateService = cartFloorStateService;
        this.cartRepository = cartRepository;
        this.cartWebSocketService = cartWebSocketService;
        this.retryScheduler = retryScheduler;
    }

    @PostConstruct
    public void connect() {

        try {
            validateBackendIdentity(
                    mqttConfig.getUsername(),
                    mqttConfig.isAllowSharedCredentials(),
                    mqttConfig.getBroker()
            );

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

    private static final String LEGACY_STATUS_TOPIC = "packcheck/v1/cart/+/status";
    private static final String LEGACY_TASK_TOPIC = "packcheck/v1/cart/+/task";
    private static final String LEGACY_FLOOR_TOPIC = "packcheck/v1/cart/+/floor";
    private static final String LEGACY_MODE_TOPIC = "packcheck/v1/cart/+/mode";

    private List<String> requiredTopics() {

        Set<String> topics = new LinkedHashSet<>();

        MqttConfig.Topics configured = mqttConfig.getTopics();
        if (configured != null) {
            addIfPresent(topics, configured.getStatus());
            addIfPresent(topics, configured.getOnline());
            addIfPresent(topics, configured.getOtaState());
            addIfPresent(topics, configured.getTask());
            addIfPresent(topics, configured.getFloor());
            addIfPresent(topics, configured.getMode());
        }

        if (mqttConfig.isLegacyTopicsEnabled()) {
            topics.add(LEGACY_STATUS_TOPIC);
            topics.add(LEGACY_TASK_TOPIC);
            topics.add(LEGACY_FLOOR_TOPIC);
            topics.add(LEGACY_MODE_TOPIC);
        }

        return List.copyOf(topics);
    }

    private static void addIfPresent(Set<String> topics, String topic) {
        if (topic != null && !topic.isBlank()) {
            topics.add(topic);
        }
    }

    @Override
    public void messageArrived(
            String topic,
            MqttMessage message) {

        if (message == null || message.getPayload() == null) {
            System.err.println("Ignored empty MQTT message on topic: " + topic);
            return;
        }

        String payload =
                new String(
                        message.getPayload(),
                        StandardCharsets.UTF_8
                );

        System.out.println("MQTT MESSAGE RECEIVED");
        System.out.println("Topic: " + topic);
        System.out.println("Payload: " + payload);

        ParsedCartTopic parsedTopic;
        try {
            parsedTopic = parseTopic(topic);
        } catch (IllegalArgumentException exception) {
            System.err.println(
                    "Rejected malformed MQTT topic '" + topic + "': "
                            + exception.getMessage()
            );
            return;
        }

        if (parsedTopic.legacy() && !mqttConfig.isLegacyTopicsEnabled()) {
            System.err.println(
                    "Ignored un-namespaced legacy MQTT topic (legacy compatibility disabled): "
                            + topic
            );
            return;
        }

        if (!"status".equals(parsedTopic.channel())) {
            return;
        }

        try {
            Cart cart;
            Long hotelId;
            String topicCartId = parsedTopic.cartId();
            String canonicalCartId = canonicalizeCartId(topicCartId);

            if (parsedTopic.legacy()) {
                List<Cart> matches =
                        cartRepository.findAllByCanonicalCartId(canonicalCartId);
                if (matches.isEmpty()) {
                    throw new IllegalArgumentException(
                            "Cart not found: " + topicCartId
                    );
                }
                if (matches.size() > 1) {
                    throw new IllegalArgumentException(
                            "Ambiguous legacy MQTT topic for cart '"
                                    + topicCartId
                                    + "' shared across "
                                    + matches.size()
                                    + " hotels."
                    );
                }
                cart = matches.get(0);
                if (cart.getHotel() == null
                        || cart.getHotel().getHotelId() == null
                        || cart.getHotel().getHotelId() <= 0) {
                    throw new IllegalArgumentException(
                            "Cart has no valid hotel assignment: " + topicCartId
                    );
                }
                hotelId = cart.getHotel().getHotelId();
            } else {
                hotelId = parsedTopic.hotelId();
                cart = cartRepository
                        .findByCanonicalCartIdAndHotelHotelId(
                                canonicalCartId,
                                hotelId
                        )
                        .orElseThrow(() ->
                                new IllegalArgumentException(
                                        "Cart not found for hotel "
                                                + hotelId
                                                + ": "
                                                + topicCartId
                                )
                        );
                if (cart.getHotel() != null
                        && cart.getHotel().getHotelId() != null
                        && !hotelId.equals(cart.getHotel().getHotelId())) {
                    throw new IllegalArgumentException(
                            "Mismatched hotel assignment for cart "
                                    + topicCartId
                                    + ": expected "
                                    + hotelId
                    );
                }
                if (cart.getCartId() != null
                        && !canonicalCartId.equals(canonicalizeCartId(cart.getCartId()))) {
                    throw new IllegalArgumentException(
                            "Mismatched cart identifier for hotel "
                                    + hotelId
                                    + ": expected "
                                    + topicCartId
                    );
                }
            }

            CartStatusMessage status =
                    objectMapper.readValue(
                            payload,
                            CartStatusMessage.class
                    );

            if (status == null) {
                throw new IllegalArgumentException("Status payload must not be null.");
            }

            validatePayloadIdentifiers(status, hotelId, canonicalCartId);

            String resolvedCartId =
                    cart.getCartId() != null && !cart.getCartId().isBlank()
                            ? cart.getCartId()
                            : topicCartId;

            Integer floor =
                    floorConfigurationService
                            .getFloorFromScannedBssids(
                                    hotelId,
                                    status.getBssids()
                            );

            if (floor == null) {
                floor = cartFloorStateService.getLastKnownFloor(hotelId, resolvedCartId);
            }

            if (cartFloorStateService.hasFloorChanged(
                    hotelId,
                    resolvedCartId,
                    floor)) {

                if (parsedTopic.legacy()) {
                    publishLegacyFloorUpdate(topicCartId, floor);
                } else {
                    publishFloorUpdate(
                            hotelId,
                            topicCartId,
                            floor
                    );
                }
            }

            System.out.println(
                    "Hotel ID: " + hotelId
            );

            System.out.println(
                    "Cart ID: " + resolvedCartId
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

            String taskId = normalizeOptionalText(status.getTaskId());
            String refused = normalizeRefusalReason(status.getRefused());

            Map<String, Object> firebaseStatus =
                    new HashMap<>();

            firebaseStatus.put(
                    "hotelId",
                    hotelId
            );

            firebaseStatus.put(
                    "cartId",
                    resolvedCartId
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
                    "taskId",
                    taskId
            );

            firebaseStatus.put(
                    "refused",
                    refused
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
                    hotelId,
                    resolvedCartId,
                    firebaseStatus
            );

            if (cartWebSocketService != null) {
                CartWebSocketStatus wsStatus = new CartWebSocketStatus();
                wsStatus.setHotelId(hotelId);
                wsStatus.setCartId(resolvedCartId);
                wsStatus.setFloor(floor);
                wsStatus.setTaskStatus(status.getTaskStatus());
                wsStatus.setOccupancy(status.getOccupancy());
                wsStatus.setMotion(status.getMotion());
                wsStatus.setBattery(status.getBattery());
                wsStatus.setTaskId(taskId);
                wsStatus.setRefused(refused);
                cartWebSocketService.publishCartStatus(wsStatus);
            }

            resolvePendingTaskAck(
                    hotelId,
                    canonicalCartId,
                    taskId,
                    status.getTaskStatus(),
                    refused
            );

            System.out.println(
                    "FIREBASE CART STATUS UPDATE REQUESTED"
            );

            System.out.println(
                    "Hotel ID: " + hotelId
            );

            System.out.println(
                    "Cart ID: " + resolvedCartId
            );

            System.out.println(
                    "Firebase Path: cartStatus/" + hotelId + "/" + resolvedCartId
            );

        } catch (Exception e) {

            System.err.println(
                    "Failed to process cart status: "
                            + e.getMessage()
            );
        }
    }

    static ParsedCartTopic parseTopic(String topic) {
        if (topic == null || topic.isBlank()) {
            throw new IllegalArgumentException("Topic must not be blank.");
        }

        String[] parts = topic.split("/", -1);

        if (parts.length == 7
                && "packcheck".equals(parts[0])
                && "v1".equals(parts[1])
                && "hotel".equals(parts[2])
                && "cart".equals(parts[4])) {
            Long hotelId = parsePositiveHotelId(parts[3]);
            String cartId = validateCartIdSegment(parts[5]);
            String channel = validateChannel(parts[6]);
            return new ParsedCartTopic(hotelId, cartId, channel, false);
        }

        if (parts.length == 8
                && "packcheck".equals(parts[0])
                && "v1".equals(parts[1])
                && "hotel".equals(parts[2])
                && "cart".equals(parts[4])
                && "ota".equals(parts[6])
                && "state".equals(parts[7])) {
            Long hotelId = parsePositiveHotelId(parts[3]);
            String cartId = validateCartIdSegment(parts[5]);
            return new ParsedCartTopic(hotelId, cartId, "ota/state", false);
        }

        if (parts.length == 5
                && "packcheck".equals(parts[0])
                && "v1".equals(parts[1])
                && "cart".equals(parts[2])) {
            String cartId = validateCartIdSegment(parts[3]);
            String channel = validateChannel(parts[4]);
            return new ParsedCartTopic(null, cartId, channel, true);
        }

        if (parts.length == 6
                && "packcheck".equals(parts[0])
                && "v1".equals(parts[1])
                && "cart".equals(parts[2])
                && "ota".equals(parts[4])
                && "state".equals(parts[5])) {
            String cartId = validateCartIdSegment(parts[3]);
            return new ParsedCartTopic(null, cartId, "ota/state", true);
        }

        throw new IllegalArgumentException("Unsupported MQTT topic structure: " + topic);
    }

    static Long parsePositiveHotelId(String segment) {
        if (segment == null || segment.isEmpty() || !segment.matches("^[1-9][0-9]*$")) {
            throw new IllegalArgumentException("Invalid hotelId segment: " + segment);
        }
        try {
            long parsed = Long.parseLong(segment);
            if (parsed <= 0) {
                throw new IllegalArgumentException("Hotel ID must be positive: " + segment);
            }
            return parsed;
        } catch (NumberFormatException exception) {
            throw new IllegalArgumentException("Invalid numeric hotelId: " + segment, exception);
        }
    }

    static String validateCartIdSegment(String segment) {
        if (segment == null || segment.isBlank()) {
            throw new IllegalArgumentException("Cart ID must not be empty.");
        }
        for (int i = 0; i < segment.length(); i++) {
            char ch = segment.charAt(i);
            if (Character.isWhitespace(ch) || Character.isISOControl(ch)
                    || ch == '/' || ch == '+' || ch == '#') {
                throw new IllegalArgumentException("Cart ID contains invalid MQTT characters: " + segment);
            }
        }
        return segment;
    }

    private static String validateChannel(String channel) {
        if (channel == null || channel.isEmpty()) {
            throw new IllegalArgumentException("Topic channel must not be empty.");
        }
        for (int i = 0; i < channel.length(); i++) {
            char ch = channel.charAt(i);
            if (Character.isWhitespace(ch) || ch == '+' || ch == '#') {
                throw new IllegalArgumentException("Invalid topic channel: " + channel);
            }
        }
        return channel;
    }

    private static void validatePayloadIdentifiers(
            CartStatusMessage status,
            Long expectedHotelId,
            String expectedCanonicalCartId) {
        if (status.getHotelId() != null) {
            if (status.getHotelId() <= 0 || !expectedHotelId.equals(status.getHotelId())) {
                throw new IllegalArgumentException(
                        "Mismatched hotelId in payload: expected "
                                + expectedHotelId
                                + ", got "
                                + status.getHotelId()
                );
            }
        }
        if (status.getCartId() != null) {
            String payloadCartId = validateCartIdSegment(status.getCartId());
            if (!expectedCanonicalCartId.equals(canonicalizeCartId(payloadCartId))) {
                throw new IllegalArgumentException(
                        "Mismatched cartId in payload: expected "
                                + expectedCanonicalCartId
                                + ", got "
                                + status.getCartId()
                );
            }
        }
    }

    private static String canonicalizeCartId(String cartId) {
        if (cartId == null || cartId.isBlank()) {
            throw new IllegalArgumentException("Cart ID must not be empty.");
        }
        return cartId.trim().toUpperCase(Locale.ROOT);
    }

    record ParsedCartTopic(Long hotelId, String cartId, String channel, boolean legacy) {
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

        return buildTaskRequestPayload(
                requestedFloor,
                requestedRoom,
                taskType,
                null
        );
    }

    String buildTaskRequestPayload(
            int requestedFloor,
            String requestedRoom,
            TaskType taskType,
            String taskId) throws JacksonException {

        if (taskType == null) {
            throw new IllegalArgumentException("taskType must not be null");
        }

        String normalizedTaskId = validateOptionalTaskId(taskId);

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

        if (normalizedTaskId != null) {
            payloadMap.put(
                    "taskId",
                    normalizedTaskId
            );
        }

        return objectMapper.writeValueAsString(
                payloadMap
        );
    }

    static String buildCartClientId(Long hotelId, String cartId) {
        if (hotelId == null || hotelId <= 0) {
            throw new IllegalArgumentException("Hotel ID must be a positive number.");
        }
        String validCartId = validateCartIdSegment(cartId);
        return "h" + hotelId + "-" + validCartId;
    }

    static String buildCartUsername(Long hotelId, String cartId) {
        return "cart-" + buildCartClientId(hotelId, cartId);
    }

    private static final Set<String> SHARED_DEV_USERNAMES = Set.of(
            "shared",
            "shared-dev",
            "dev",
            "local",
            "test",
            "demo",
            "default",
            "guest",
            "admin",
            "packcheck",
            "packcheck-dev"
    );

    static void validateBackendIdentity(String username) {
        validateBackendIdentity(username, false, null);
    }

    static void validateBackendIdentity(
            String username,
            boolean allowSharedCredentials,
            String broker) {
        if (username == null || username.isBlank()) {
            throw new IllegalArgumentException(
                    "MQTT_USERNAME must be set to a dedicated backend identity."
            );
        }
        String normalized = username.trim().toLowerCase(Locale.ROOT);
        if (normalized.startsWith("cart-")) {
            throw new IllegalArgumentException(
                    "Backend MQTT username must not use a per-cart identity (cart-*)."
            );
        }
        if (allowSharedCredentials) {
            if (isManagedCloudBroker(broker)) {
                throw new IllegalArgumentException(
                        "Shared MQTT credentials are permitted only for local development, "
                                + "not managed cloud broker: " + broker
                );
            }
            return;
        }
        if (SHARED_DEV_USERNAMES.contains(normalized)) {
            throw new IllegalArgumentException(
                    "Shared/development MQTT username '" + username
                            + "' cannot be used in production configuration."
            );
        }
    }

    private static boolean isManagedCloudBroker(String broker) {
        if (broker == null || broker.isBlank()) {
            return false;
        }
        String host = broker.trim().toLowerCase(Locale.ROOT);
        return host.endsWith(".emqxsl.com")
                || host.endsWith(".emqx.io")
                || host.endsWith(".hivemq.cloud");
    }

    static String buildHotelCartTopic(
            Long hotelId,
            String cartId,
            String channel) {

        if (hotelId == null || hotelId <= 0) {
            throw new IllegalArgumentException("Hotel ID must be a positive number.");
        }

        String validCartId = validateCartIdSegment(cartId);
        String validChannel = validateChannel(channel);

        return "packcheck/v1/hotel/"
                + hotelId
                + "/cart/"
                + validCartId
                + "/"
                + validChannel;
    }

    public void publishTaskRequest(
            Long hotelId,
            String cartId,
            int requestedFloor,
            String requestedRoom,
            TaskType taskType) {

        publishTaskRequest(
                hotelId,
                cartId,
                requestedFloor,
                requestedRoom,
                taskType,
                null
        );
    }

    public void publishTaskRequest(
            Long hotelId,
            String cartId,
            int requestedFloor,
            String requestedRoom,
            TaskType taskType,
            String taskId) {

        String topic = buildHotelCartTopic(hotelId, cartId, "task");
        String normalizedTaskId = validateOptionalTaskId(taskId);

        String payload;

        try {
            payload =
                    buildTaskRequestPayload(
                            requestedFloor,
                            requestedRoom,
                            taskType,
                            normalizedTaskId
                    );
        } catch (JacksonException e) {
            System.err.println(
                    "Failed to serialize task request: " + e.getMessage()
            );
            throw new IllegalStateException(
                    "Unable to send task request to cart",
                    e
            );
        }

        publishJson(
                topic,
                payload,
                "TASK REQUEST PUBLISHED",
                "Unable to send task request to cart",
                false
        );
    }

    public void dispatchTaskRequest(
            Long hotelId,
            String cartId,
            int requestedFloor,
            String requestedRoom,
            TaskType taskType,
            String taskId) {

        String normalizedTaskId = validateOptionalTaskId(taskId);
        if (normalizedTaskId == null) {
            throw new IllegalArgumentException("taskId must not be blank.");
        }

        String validCartId = validateCartIdSegment(cartId);
        String canonicalCartId = canonicalizeCartId(validCartId);
        TaskAckKey ackKey = new TaskAckKey(hotelId, canonicalCartId, normalizedTaskId);
        CompletableFuture<TaskAckResult> waiter = new CompletableFuture<>();
        CompletableFuture<TaskAckResult> existingWaiter = pendingTaskAcks.putIfAbsent(ackKey, waiter);
        if (existingWaiter != null) {
            throw new TaskRejectedException(
                    "A task request with this ID is already in progress.",
                    "DUPLICATE_TASK",
                    normalizedTaskId
            );
        }

        try {
            publishTaskRequest(
                    hotelId,
                    validCartId,
                    requestedFloor,
                    requestedRoom,
                    taskType,
                    normalizedTaskId
            );

            TaskAckResult outcome = waiter.get(resolveTaskAckTimeoutMs(), TimeUnit.MILLISECONDS);
            if (outcome.rejected()) {
                throw new TaskRejectedException(
                        formatRefusalMessage(validCartId, outcome.reason()),
                        outcome.reason(),
                        normalizedTaskId
                );
            }
        } catch (TimeoutException exception) {
            throw new TaskRejectedException(
                    "Cart " + validCartId + " did not acknowledge the task request.",
                    "NO_ACK",
                    normalizedTaskId
            );
        } catch (InterruptedException exception) {
            Thread.currentThread().interrupt();
            throw new TaskRejectedException(
                    "Interrupted while waiting for cart acknowledgment.",
                    "INTERRUPTED",
                    normalizedTaskId
            );
        } catch (ExecutionException exception) {
            throw new IllegalStateException(
                    "Failed while awaiting cart acknowledgment",
                    exception.getCause()
            );
        } finally {
            pendingTaskAcks.remove(ackKey, waiter);
        }
    }

    private void resolvePendingTaskAck(
            Long hotelId,
            String canonicalCartId,
            String taskId,
            String taskStatus,
            String refused) {

        if (taskId == null) {
            return;
        }

        TaskAckKey ackKey = new TaskAckKey(hotelId, canonicalCartId, taskId);
        CompletableFuture<TaskAckResult> waiter = pendingTaskAcks.get(ackKey);
        if (waiter == null) {
            return;
        }

        if (refused != null) {
            waiter.complete(new TaskAckResult(true, refused, taskStatus));
            return;
        }

        if (taskStatus != null
                && !taskStatus.isBlank()
                && !"IDLE".equalsIgnoreCase(taskStatus.trim())) {
            waiter.complete(new TaskAckResult(false, null, taskStatus.trim()));
        }
    }

    private long resolveTaskAckTimeoutMs() {
        if (mqttConfig != null && mqttConfig.getTaskAckTimeoutMs() > 0) {
            return mqttConfig.getTaskAckTimeoutMs();
        }
        return DEFAULT_TASK_ACK_TIMEOUT_MS;
    }

    private static String validateOptionalTaskId(String taskId) {
        String normalized = normalizeOptionalText(taskId);
        if (normalized != null && normalized.length() > MAX_TASK_ID_LENGTH) {
            throw new IllegalArgumentException(
                    "taskId must be at most " + MAX_TASK_ID_LENGTH + " characters"
            );
        }
        return normalized;
    }

    private static String normalizeOptionalText(String value) {
        if (value == null || value.isBlank()) {
            return null;
        }
        return value.trim();
    }

    private static String normalizeRefusalReason(String value) {
        String normalized = normalizeOptionalText(value);
        return normalized == null ? null : normalized.toUpperCase(Locale.ROOT);
    }

    private static String formatRefusalMessage(String cartId, String reason) {
        return switch (reason) {
            case "BUSY" -> "Cart " + cartId + " rejected the task because it is busy.";
            case "MAINTENANCE" -> "Cart " + cartId + " is in maintenance mode.";
            case "NOT_READY" -> "Cart " + cartId + " is not ready to accept a task.";
            case "UPDATING" -> "Cart " + cartId + " is updating firmware and cannot accept tasks.";
            default -> "Cart " + cartId + " rejected the task (" + reason + ").";
        };
    }

    private record TaskAckKey(Long hotelId, String canonicalCartId, String taskId) {
    }

    private record TaskAckResult(boolean rejected, String reason, String taskStatus) {
    }

    public void publishFloorUpdate(
            Long hotelId,
            String cartId,
            int floor) {

        String topic = buildHotelCartTopic(hotelId, cartId, "floor");
        String payload = buildFloorUpdatePayload(floor);

        publishJson(
                topic,
                payload,
                "FLOOR UPDATE PUBLISHED",
                "Unable to send floor update to cart",
                false
        );
    }

    private void publishLegacyFloorUpdate(
            String cartId,
            int floor) {

        String topic =
                "packcheck/v1/cart/"
                        + validateCartIdSegment(cartId)
                        + "/floor";
        String payload = buildFloorUpdatePayload(floor);

        publishJson(
                topic,
                payload,
                "FLOOR UPDATE PUBLISHED",
                "Unable to send floor update to cart",
                false
        );
    }

    public void publishModeUpdate(
            Long hotelId,
            String cartId,
            CartMode mode) {

        if (mode == null) {
            throw new IllegalArgumentException("Cart mode must not be null.");
        }

        String topic = buildHotelCartTopic(hotelId, cartId, "mode");
        String payload =
                """
                {
                    "mode": "%s"
                }
                """.formatted(
                        mode.name()
                );

        publishJson(
                topic,
                payload,
                "MODE UPDATE PUBLISHED",
                "Unable to send mode update to cart",
                false
        );
    }

    private static String buildFloorUpdatePayload(int floor) {
        return """
                {
                    "floor": %d
                }
                """.formatted(floor);
    }

    private void publishJson(
            String topic,
            String payload,
            String logTitle,
            String errorMessage,
            boolean retained) {

        if (mqttClient == null) {
            throw new IllegalStateException(errorMessage + " (MQTT client not initialized)");
        }

        try {
            MqttMessage message =
                    new MqttMessage(
                            payload.getBytes(StandardCharsets.UTF_8)
                    );
            message.setQos(1);
            message.setRetained(retained);

            mqttClient.publish(topic, message);

            System.out.println(logTitle);
            System.out.println("Topic: " + topic);
            System.out.println("Payload: " + payload);

        } catch (MqttException e) {
            System.err.println(
                    logTitle + " failed: " + e.getMessage()
            );
            throw new IllegalStateException(
                    errorMessage,
                    e
            );
        }
    }
}
