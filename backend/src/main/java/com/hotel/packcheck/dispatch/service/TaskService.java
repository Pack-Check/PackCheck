package com.hotel.packcheck.dispatch.service;

import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.cart.service.CartService;
import com.hotel.packcheck.common.config.MqttConfig;
import com.hotel.packcheck.dispatch.domain.CartRequest;
import com.hotel.packcheck.dispatch.domain.FailureReason;
import com.hotel.packcheck.dispatch.domain.RequestStatus;
import com.hotel.packcheck.dispatch.dto.TaskRequest;
import com.hotel.packcheck.dispatch.exception.TaskRejectedException;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.telemetry.state.CartState;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import lombok.RequiredArgsConstructor;
import org.springframework.dao.DataIntegrityViolationException;
import org.springframework.stereotype.Service;

import java.time.Instant;
import java.util.UUID;
import java.util.concurrent.TimeoutException;
import java.util.regex.Pattern;

/**
 * Sends a cart to a room: save the request, send the task, wait for the answer.
 *
 * <p>Deliberately not one transaction: the request must be visible to the MQTT
 * thread and to other staff while this thread waits for the cart.
 */
@Service
@RequiredArgsConstructor
public class TaskService {

    /** What the cart's screen can show and hotels use. */
    private static final Pattern ROOM =
            Pattern.compile("[0-9]{1," + CartRequest.MAX_ROOM_LENGTH + "}");

    private final CartService cartService;
    private final CartStateStore cartStates;
    private final CartRequestStore store;
    private final CartRequestWatchdog watchdog;
    private final CartAnswers answers;
    private final MqttService mqttService;
    private final MqttConfig mqttConfig;

    public static boolean isValidRoom(String room) {
        return room != null && ROOM.matcher(room.trim()).matches();
    }

    /**
     * @throws TaskRejectedException    when the cart cannot take the task now
     * @throws IllegalArgumentException when the input is invalid or the cart is not this hotel's
     */
    public void sendTaskRequest(TaskRequest input, Hotel hotel) {
        if (hotel == null || hotel.getHotelId() == null || hotel.getHotelId() <= 0) {
            throw new IllegalArgumentException("Hotel not found.");
        }
        if (input == null) {
            throw new IllegalArgumentException("Request must not be empty.");
        }
        if (input.getTaskType() == null) {
            throw new IllegalArgumentException("taskType must not be null.");
        }
        if (!isValidRoom(input.getRequestedRoom())) {
            throw new IllegalArgumentException("Room must be a number with 1 to 4 digits.");
        }

        Long hotelId = hotel.getHotelId();
        Cart cart = cartService.findCartInHotel(input.getCartId(), hotelId)
                .orElseThrow(() -> new IllegalArgumentException("Cart not found for this hotel."));
        String taskId = resolveTaskId(input.getTaskId());

        if (store.isTaskIdUsed(hotelId, taskId)) {
            throw duplicateTask(taskId);
        }

        FailureReason unavailable = whyUnavailable(cart);
        if (unavailable != null) {
            throw refuse(input, hotelId, cart, taskId, unavailable);
        }

        CartRequest request;
        try {
            request = store.save(newRequest(input, hotelId, cart, taskId));
        } catch (DataIntegrityViolationException exception) {
            // Someone else was faster by a moment: the database allowed only one
            if (store.cartHasActiveRequest(cart.getCanonicalCartId())) {
                throw refuse(input, hotelId, cart, taskId, FailureReason.BUSY);
            }
            if (store.isTaskIdUsed(hotelId, taskId)) {
                throw duplicateTask(taskId);
            }
            throw exception;
        }
        watchdog.requestStarted();

        sendAndAwaitAnswer(request, cart.getCanonicalCartId());
    }

    private void sendAndAwaitAnswer(CartRequest request, String canonicalCartId) {
        Long id = request.getRequestId();
        String cartId = request.getCartId();
        String taskId = request.getTaskId();

        try (CartAnswers.Waiter waiter = answers.expect(canonicalCartId, taskId)) {
            try {
                mqttService.publishTask(cartId, request.getRequestedFloor(),
                        request.getRequestedRoom(), request.getTaskType().name(), taskId);
            } catch (RuntimeException exception) {
                store.failIfStill(id, RequestStatus.SENT, FailureReason.NOT_SENT, Instant.now());
                mqttService.publishCancel(cartId, taskId); // it may have left after all
                throw exception;
            }

            CartAnswers.Answer answer = waiter.await(mqttConfig.getTaskAckTimeoutMs());
            if (answer.refused() != null) {
                // Normally saved already by CartRequestUpdater; this covers a failed save
                store.failIfStill(id, RequestStatus.SENT,
                        FailureReason.fromRefusal(answer.refused()), Instant.now());
                throw rejected(cartId, answer.refused(), taskId);
            }
        } catch (TimeoutException exception) {
            if (store.failIfStill(id, RequestStatus.SENT, FailureReason.NO_ANSWER, Instant.now())) {
                // Otherwise the task could still appear on the cart later
                mqttService.publishCancel(cartId, taskId);
                throw rejected(cartId, "NO_ACK", taskId);
            }
            // The answer arrived in the last moment
        } catch (InterruptedException exception) {
            // The backend is stopping. The request stays SENT and is settled after the restart.
            Thread.currentThread().interrupt();
            throw rejected(cartId, "INTERRUPTED", taskId);
        }
    }

    /** Null = can be tried. An unknown live state (backend just started) is not a reason to refuse. */
    private FailureReason whyUnavailable(Cart cart) {
        if (cart.getMode() == CartMode.MAINTENANCE) {
            return FailureReason.MAINTENANCE;
        }

        CartState state = cartStates.find(cart.getCanonicalCartId()).orElse(null);
        if (state != null) {
            // Updating first: a cart that restarts for an update is also offline
            if (state.updating()) {
                return FailureReason.UPDATING;
            }
            if (Boolean.FALSE.equals(state.online())) {
                return FailureReason.OFFLINE;
            }
            if ("MAINTENANCE".equals(state.fault())) {
                return FailureReason.MAINTENANCE;
            }
            if (state.fault() != null && !"NONE".equals(state.fault())) {
                return FailureReason.FAULT;
            }
        }

        // Before the luggage check: a cart on a job normally has bags on it
        if (store.cartHasActiveRequest(cart.getCanonicalCartId())) {
            return FailureReason.BUSY;
        }
        return state != null && "OCCUPIED".equals(state.occupancy()) ? FailureReason.OCCUPIED : null;
    }

    private TaskRejectedException refuse(
            TaskRequest input, Long hotelId, Cart cart, String taskId, FailureReason reason) {
        store.saveRefused(newRequest(input, hotelId, cart, taskId), reason);
        return rejected(cart.getCartId(), reason.name(), taskId);
    }

    private static CartRequest newRequest(TaskRequest input, Long hotelId, Cart cart, String taskId) {
        return new CartRequest(
                hotelId,
                cart.getCartId(),
                taskId,
                input.getRequestedFloor(),
                input.getRequestedRoom().trim(),
                input.getTaskType(),
                Instant.now()
        );
    }

    private static TaskRejectedException rejected(String cartId, String reason, String taskId) {
        return new TaskRejectedException(
                "Cart " + cartId + " did not take the task: " + reason, reason, taskId);
    }

    private static TaskRejectedException duplicateTask(String taskId) {
        return new TaskRejectedException(
                "Task ID " + taskId + " was already used.", "DUPLICATE_TASK", taskId);
    }

    private static String resolveTaskId(String rawTaskId) {
        if (rawTaskId == null || rawTaskId.isBlank()) {
            return UUID.randomUUID().toString();
        }
        String trimmed = rawTaskId.trim();
        if (trimmed.length() > MqttService.MAX_TASK_ID_LENGTH) {
            throw new IllegalArgumentException(
                    "taskId must be at most " + MqttService.MAX_TASK_ID_LENGTH + " characters");
        }
        return trimmed;
    }
}
