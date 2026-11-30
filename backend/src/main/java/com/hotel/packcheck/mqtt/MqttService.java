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
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;

@Service
public class MqttService implements MqttCallback {

    private static final int MAX_SUBSCRIPTION_ATTEMPTS = 3;
    private static final long SUBSCRIPTION_RETRY_DELAY_SECONDS = 2L;

    private final MqttConfig mqttConfig;
    private final CartRepository cartRepository;
    private final FloorConfigurationService floorConfigurationService;
    private final ObjectMapper objectMapper;
    private final CartFloorStateService cartFloorStateService;
    private final FirebaseRealtimeService firebaseRealtimeService;
    private final ScheduledExecutorService subscriptionRetryScheduler =
            Executors.newSingleThreadScheduledExecutor(runnable -> {
                Thread thread = new Thread(runnable, "mqtt-subscription-retry");
                thread.setDaemon(true);
                return thread;
            });

    private MqttClient mqttClient;

    public MqttService(
            MqttConfig mqttConfig,
            FloorConfigurationService floorConfigurationService,
            ObjectMapper objectMapper,
            FirebaseRealtimeService firebaseRealtimeService,
            CartFloorStateService cartFloorStateService,
            CartRepository cartRepository) {

        this.mqttConfig = mqttConfig;
        this.floorConfigurationService = floorConfigurationService;
        this.objectMapper = objectMapper;
        this.firebaseRealtimeService = firebaseRealtimeService;
        this.cartFloorStateService = cartFloorStateService;
        this.cartRepository = cartRepository;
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

        mqttClient.subscribe(
                mqttConfig.getTopics().getStatus(),
                1
        );

        mqttClient.subscribe(
                mqttConfig.getTopics().getTask(),
                1
        );

        mqttClient.subscribe(
                mqttConfig.getTopics().getFloor(),
                1
        );

        mqttClient.subscribe(
                mqttConfig.getTopics().getMode(),
                1
        );

        System.out.println(
                "Subscribed to PackCheck MQTT topics."
        );
    }

    private void restoreSubscriptionsAfterReconnect() {

        String[] topics = {
                mqttConfig.getTopics().getStatus(),
                mqttConfig.getTopics().getTask(),
                mqttConfig.getTopics().getFloor(),
                mqttConfig.getTopics().getMode()
        };

        for (String topic : topics) {
            subscribeTopicWithRetry(topic, 1);
        }
    }

    private void subscribeTopicWithRetry(String topic, int attempt) {

        try {

            mqttClient.subscribe(topic, 1);
            System.out.println("Subscribed to MQTT topic: " + topic);

        } catch (MqttException e) {

            System.err.println(
                    "Failed to subscribe to MQTT topic " + topic
                            + " (attempt " + attempt + "/"
                            + MAX_SUBSCRIPTION_ATTEMPTS + "): "
                            + e.getMessage()
            );

            if (attempt < MAX_SUBSCRIPTION_ATTEMPTS) {
                subscriptionRetryScheduler.schedule(
                        () -> subscribeTopicWithRetry(topic, attempt + 1),
                        SUBSCRIPTION_RETRY_DELAY_SECONDS,
                        TimeUnit.SECONDS
                );
            } else {
                System.err.println(
                        "Giving up subscribing to MQTT topic after "
                                + MAX_SUBSCRIPTION_ATTEMPTS + " attempts: " + topic
                );
            }
        }
    }

    @PreDestroy
    public void shutdown() {
        subscriptionRetryScheduler.shutdownNow();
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
