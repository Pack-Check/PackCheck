package com.hotel.packcheck.telemetry.handler;

import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.telemetry.event.CartStatusReceived;
import com.hotel.packcheck.telemetry.firebase.FirebaseRealtimeService;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.telemetry.state.CartState;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import lombok.RequiredArgsConstructor;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.context.ApplicationEventPublisher;
import org.springframework.stereotype.Component;

import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

/** Handles {@code .../status}: the cart's task, occupancy, floor, battery and fault. */
@Component
@RequiredArgsConstructor
public class CartStatusHandler {

    private static final Logger log = LoggerFactory.getLogger(CartStatusHandler.class);

    private final CartStateStore stateStore;
    private final FirebaseRealtimeService firebaseRealtimeService;
    private final MqttService mqttService;
    private final ApplicationEventPublisher eventPublisher;

    void handle(Cart cart, CartStatusMessage status, long receivedAt) {
        String taskId = trimToNull(status.taskId());
        String refused = upperCaseOrNull(status.refused());
        long occurredAt = receivedAt - secondsToMillis(status.ago());

        CartState state = stateStore.update(
                cart.getCanonicalCartId(),
                current -> apply(current, status, taskId, refused, receivedAt, occurredAt)
        );

        Long hotelId = cart.getHotel().getHotelId();
        firebaseRealtimeService.updateCartStatus(
                hotelId,
                cart.getCartId(),
                firebaseFields(cart, state, refused)
        );

        eventPublisher.publishEvent(new CartStatusReceived(
                hotelId,
                cart.getCanonicalCartId(),
                taskId,
                trimToNull(status.taskStatus()),
                refused,
                occurredAt
        ));

        if (status.isConnectMessage()) {
            correctModeIfDifferent(cart, status.fault());
        }
    }

    private static CartState apply(
            CartState current,
            CartStatusMessage status,
            String taskId,
            String refused,
            long receivedAt,
            long occurredAt) {

        boolean connected = status.isConnectMessage();
        return new CartState(
                trimToNull(status.taskStatus()),
                // A refusal carries the rejected task's ID: keep the active one.
                refused == null ? taskId : current.activeTaskId(),
                status.occupancy(),
                status.motion(),
                status.floor(),
                status.battery(),
                status.fault(),
                current.online(),
                !connected && current.updating(),
                connected ? status.fw() : current.firmware(),
                connected ? Long.valueOf(receivedAt - secondsToMillis(status.up())) : current.bootedAt(),
                occurredAt
        );
    }

    private static Map<String, Object> firebaseFields(Cart cart, CartState state, String refused) {
        Map<String, Object> fields = new HashMap<>();
        fields.put("hotelId", cart.getHotel().getHotelId());
        fields.put("cartId", cart.getCartId());
        fields.put("taskStatus", state.taskStatus());
        if (refused == null) {
            // Left out of a refusal, so Firebase keeps the active task's ID
            // even when this backend has just restarted and does not know it.
            fields.put("taskId", state.activeTaskId());
        }
        fields.put("refused", refused);
        fields.put("occupancy", state.occupancy());
        fields.put("motion", state.motion());
        fields.put("floor", state.floor());
        fields.put("battery", state.battery());
        fields.put("fault", state.fault());
        fields.put("updating", state.updating());
        fields.put("updatedAt", state.updatedAt());
        return fields;
    }

    /**
     * The mode is retained on the broker, so normally the cart already has it.
     * This repairs the cases where the stored message is missing or old.
     */
    private void correctModeIfDifferent(Cart cart, String fault) {
        CartMode reported = reportedMode(fault);
        if (reported == null || reported == cart.getMode()) {
            return;
        }
        log.info("Cart {} connected in mode {}, sending {}.",
                cart.getCartId(), reported, cart.getMode());
        mqttService.republishMode(cart.getCartId(), cart.getMode());
    }

    /** SENSOR and CALIBRATION hide the mode, so nothing can be compared then. */
    private static CartMode reportedMode(String fault) {
        if ("NONE".equals(fault)) {
            return CartMode.ACTIVE;
        }
        return "MAINTENANCE".equals(fault) ? CartMode.MAINTENANCE : null;
    }

    private static long secondsToMillis(Long seconds) {
        return seconds == null ? 0L : Math.max(0L, seconds) * 1000L;
    }

    private static String trimToNull(String value) {
        return value == null || value.isBlank() ? null : value.trim();
    }

    private static String upperCaseOrNull(String value) {
        String trimmed = trimToNull(value);
        return trimmed == null ? null : trimmed.toUpperCase(Locale.ROOT);
    }
}
