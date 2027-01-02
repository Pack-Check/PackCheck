package com.hotel.packcheck.dispatch.service;

import com.hotel.packcheck.cart.event.CartRemoved;
import com.hotel.packcheck.dispatch.domain.FailureReason;
import com.hotel.packcheck.dispatch.domain.RequestStatus;
import com.hotel.packcheck.telemetry.event.CartStatusReceived;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import lombok.RequiredArgsConstructor;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.context.event.EventListener;
import org.springframework.stereotype.Component;

import java.time.Instant;
import java.util.Optional;

/** Keeps saved requests up to date with what carts report. */
@Component
@RequiredArgsConstructor
public class CartRequestUpdater {

    private static final Logger log = LoggerFactory.getLogger(CartRequestUpdater.class);

    private final CartRequestStore store;
    private final CartAnswers answers;
    private final MqttService mqttService;

    /** Runs on the MQTT thread: never wait for the broker or a cart in here. */
    @EventListener
    public void onCartStatus(CartStatusReceived event) {
        try {
            save(event);
        } catch (RuntimeException exception) {
            // The rest of the message handling must go on
            log.error("Request of cart {} could not be updated.", event.canonicalCartId(), exception);
        } finally {
            // After saving, so the sender finds the request up to date
            answer(event);
        }
    }

    private void save(CartStatusReceived event) {
        Instant now = Instant.now();
        Instant occurredAt = Instant.ofEpochMilli(event.occurredAt());

        if (event.refused() != null) {
            if (event.taskId() != null) {
                store.cartRefused(event.hotelId(), event.canonicalCartId(), event.taskId(),
                        FailureReason.fromRefusal(event.refused()), now);
            }
            return;
        }

        if ("IDLE".equalsIgnoreCase(event.taskStatus())) {
            store.cartIsIdle(event.canonicalCartId(), occurredAt, now);
            return;
        }

        Optional<RequestStatus> reported = RequestStatus.fromCart(event.taskStatus());
        if (reported.isEmpty() || event.taskId() == null) {
            return;
        }
        store.cartReports(event.hotelId(), event.canonicalCartId(), event.taskId(),
                reported.get(), occurredAt
        ).ifPresent(ended -> {
            log.info("Cart {} still has request {}, which ended as {}: cancelling it on the cart.",
                    ended.getCartId(), ended.getRequestId(), ended.getStatus());
            mqttService.publishCancel(ended.getCartId(), ended.getTaskId());
        });
    }

    private void answer(CartStatusReceived event) {
        if (event.taskId() == null) {
            return;
        }
        if (event.refused() != null || RequestStatus.fromCart(event.taskStatus()).isPresent()) {
            answers.received(event.canonicalCartId(), event.taskId(), event.refused());
        }
    }

    /** Part of the removal's transaction: both are saved, or neither. */
    @EventListener
    public void onCartRemoved(CartRemoved event) {
        store.cartRemoved(event.canonicalCartId(), Instant.now()).ifPresent(request ->
                mqttService.publishCancel(request.getCartId(), request.getTaskId()));
    }
}
