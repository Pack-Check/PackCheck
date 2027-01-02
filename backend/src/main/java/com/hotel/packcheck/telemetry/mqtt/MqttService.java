package com.hotel.packcheck.telemetry.mqtt;

import com.hotel.packcheck.cart.domain.CartMode;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Service;
import tools.jackson.databind.ObjectMapper;

import java.util.LinkedHashMap;
import java.util.Map;

/** Messages from the backend to a cart: tasks, cancels and the cart mode. */
@Service
public class MqttService {

    private static final Logger log = LoggerFactory.getLogger(MqttService.class);

    /** The cart ignores a task with a longer ID. */
    public static final int MAX_TASK_ID_LENGTH = 39;

    private final MqttConnection mqttConnection;
    private final ObjectMapper objectMapper;

    public MqttService(MqttConnection mqttConnection, ObjectMapper objectMapper) {
        this.mqttConnection = mqttConnection;
        this.objectMapper = objectMapper;
    }

    // ---------------------------------------------------------------------
    // Mode (retained: a cart that connects later still gets it)
    // ---------------------------------------------------------------------

    public void publishModeUpdate(String cartId, CartMode mode) {
        publish(
                new CartTopic(cartId, CartTopic.Channel.MODE),
                modePayload(mode),
                true,
                "Unable to send mode update to cart"
        );
    }

    /**
     * Sends the mode again without waiting for the broker, so it can be
     * called while an incoming message is being handled.
     */
    public void republishMode(String cartId, CartMode mode) {
        String topic = new CartTopic(cartId, CartTopic.Channel.MODE).name();
        mqttConnection.publishAsync(topic, modePayload(mode), true);
    }

    private static String modePayload(CartMode mode) {
        if (mode == null) {
            throw new IllegalArgumentException("Cart mode must not be null.");
        }
        return "{\"mode\":\"" + mode.name() + "\"}";
    }

    // ---------------------------------------------------------------------
    // Tasks (never retained: a stored task would be stale)
    // ---------------------------------------------------------------------

    /** Hands a task to the broker. The cart answers later with a status message. */
    public void publishTask(
            String cartId,
            int requestedFloor,
            String requestedRoom,
            String taskType,
            String taskId) {

        publish(
                new CartTopic(cartId, CartTopic.Channel.TASK),
                buildTaskRequestPayload(requestedFloor, requestedRoom, taskType, taskId),
                false,
                "Unable to send task request to cart"
        );
    }

    /**
     * Tells the cart to drop a task. The cart ignores it unless this is its
     * current task. Does not wait for the broker, so it can be called while an
     * incoming message is being handled; a failure is only logged.
     */
    public void publishCancel(String cartId, String taskId) {
        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("action", "cancel");
        payload.put("taskId", requireValidTaskId(taskId));

        String topic = new CartTopic(cartId, CartTopic.Channel.TASK).name();
        mqttConnection.publishAsync(topic, objectMapper.writeValueAsString(payload), false);
        log.info("Sent a cancel on {}.", topic);
    }

    String buildTaskRequestPayload(
            int requestedFloor,
            String requestedRoom,
            String taskType,
            String taskId) {

        if (taskType == null || taskType.isBlank()) {
            throw new IllegalArgumentException("taskType must not be blank");
        }

        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("requestedFloor", requestedFloor);
        payload.put("requestedRoom", String.valueOf(requestedRoom));
        payload.put("taskType", taskType);
        payload.put("taskId", requireValidTaskId(taskId));

        return objectMapper.writeValueAsString(payload);
    }

    private void publish(CartTopic topic, String payload, boolean retained, String errorMessage) {
        try {
            mqttConnection.publish(topic.name(), payload, retained);
            log.info("Published on {}", topic.name());
            log.debug("Payload on {}: {}", topic.name(), payload);
        } catch (MqttException exception) {
            log.error("Publish on {} failed: {}", topic.name(), exception.toString());
            throw new IllegalStateException(errorMessage, exception);
        }
    }

    private static String requireValidTaskId(String taskId) {
        if (taskId == null || taskId.isBlank()) {
            throw new IllegalArgumentException("taskId must not be blank.");
        }
        String trimmed = taskId.trim();
        if (trimmed.length() > MAX_TASK_ID_LENGTH) {
            throw new IllegalArgumentException(
                    "taskId must be at most " + MAX_TASK_ID_LENGTH + " characters");
        }
        return trimmed;
    }
}
