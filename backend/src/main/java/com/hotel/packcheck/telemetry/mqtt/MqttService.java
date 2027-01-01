package com.hotel.packcheck.telemetry.mqtt;

import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.common.config.MqttConfig;
import com.hotel.packcheck.dispatch.domain.TaskType;
import com.hotel.packcheck.dispatch.exception.TaskRejectedException;
import com.hotel.packcheck.telemetry.event.CartStatusReceived;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.context.event.EventListener;
import org.springframework.stereotype.Service;
import tools.jackson.databind.ObjectMapper;

import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

/**
 * Messages from the backend to a cart: tasks and the cart mode.
 *
 * <p>Waiting for the cart's answer to a task also lives here for now; it moves
 * to the dispatch module in Phase 4.
 */
@Service
public class MqttService {

    private static final Logger log = LoggerFactory.getLogger(MqttService.class);

    /** The cart ignores a task with a longer ID. */
    public static final int MAX_TASK_ID_LENGTH = 39;
    private static final long DEFAULT_TASK_ACK_TIMEOUT_MS = 3000L;

    private final MqttConfig mqttConfig;
    private final MqttConnection mqttConnection;
    private final ObjectMapper objectMapper;

    private final Map<TaskAckKey, CompletableFuture<TaskAckResult>> pendingTaskAcks =
            new ConcurrentHashMap<>();

    public MqttService(
            MqttConfig mqttConfig,
            MqttConnection mqttConnection,
            ObjectMapper objectMapper) {

        this.mqttConfig = mqttConfig;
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

    /**
     * Sends a task and waits until the cart accepts it for display or refuses it.
     *
     * @throws TaskRejectedException when the cart refuses or does not answer
     */
    public void dispatchTaskRequest(
            String cartId,
            int requestedFloor,
            String requestedRoom,
            TaskType taskType,
            String taskId) {

        String normalizedTaskId = requireValidTaskId(taskId);
        CartTopic topic = new CartTopic(cartId, CartTopic.Channel.TASK);
        String payload = buildTaskRequestPayload(
                requestedFloor, requestedRoom, taskType, normalizedTaskId);

        TaskAckKey ackKey = new TaskAckKey(canonicalCartId(cartId), normalizedTaskId);
        CompletableFuture<TaskAckResult> waiter = new CompletableFuture<>();
        if (pendingTaskAcks.putIfAbsent(ackKey, waiter) != null) {
            throw new TaskRejectedException(
                    "A task request with this ID is already in progress.",
                    "DUPLICATE_TASK",
                    normalizedTaskId
            );
        }

        try {
            publish(topic, payload, false, "Unable to send task request to cart");

            TaskAckResult outcome = waiter.get(taskAckTimeoutMs(), TimeUnit.MILLISECONDS);
            if (outcome.refused() != null) {
                throw new TaskRejectedException(
                        refusalMessage(cartId, outcome.refused()),
                        outcome.refused(),
                        normalizedTaskId
                );
            }
        } catch (TimeoutException exception) {
            throw new TaskRejectedException(
                    "Cart " + cartId + " did not acknowledge the task request.",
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

    /** A status that names a waiting task is the cart's answer to it. */
    @EventListener
    public void onCartStatus(CartStatusReceived status) {
        if (status.taskId() == null) {
            return;
        }

        CompletableFuture<TaskAckResult> waiter = pendingTaskAcks.get(
                new TaskAckKey(status.canonicalCartId(), status.taskId()));
        if (waiter == null) {
            return;
        }

        if (status.refused() != null) {
            waiter.complete(new TaskAckResult(status.refused()));
        } else if (status.taskStatus() != null
                && !"IDLE".equalsIgnoreCase(status.taskStatus())) {
            waiter.complete(new TaskAckResult(null));
        }
    }

    String buildTaskRequestPayload(
            int requestedFloor,
            String requestedRoom,
            TaskType taskType,
            String taskId) {

        if (taskType == null) {
            throw new IllegalArgumentException("taskType must not be null");
        }

        Map<String, Object> payload = new LinkedHashMap<>();
        payload.put("requestedFloor", requestedFloor);
        payload.put("requestedRoom", String.valueOf(requestedRoom));
        payload.put("taskType", taskType.name());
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

    private long taskAckTimeoutMs() {
        return mqttConfig.getTaskAckTimeoutMs() > 0
                ? mqttConfig.getTaskAckTimeoutMs()
                : DEFAULT_TASK_ACK_TIMEOUT_MS;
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

    private static String canonicalCartId(String cartId) {
        return cartId.trim().toUpperCase(Locale.ROOT);
    }

    private static String refusalMessage(String cartId, String reason) {
        return switch (reason) {
            case "BUSY" -> "Cart " + cartId + " rejected the task because it is busy.";
            case "MAINTENANCE" -> "Cart " + cartId + " is in maintenance mode.";
            case "NOT_READY" -> "Cart " + cartId + " is not ready to accept a task.";
            case "UPDATING" -> "Cart " + cartId + " is updating firmware and cannot accept tasks.";
            default -> "Cart " + cartId + " rejected the task (" + reason + ").";
        };
    }

    private record TaskAckKey(String canonicalCartId, String taskId) {
    }

    /** @param refused the cart's reason, or null when it took the task */
    private record TaskAckResult(String refused) {
    }
}
