package com.hotel.packcheck.dispatch.domain;

import java.util.Locale;
import java.util.Optional;

/**
 * Where a request is. The active ones are in the order they happen; a request
 * only moves forward, and may skip a step.
 */
public enum RequestStatus {

    /** Saved and sent; the cart has not answered yet. */
    SENT,
    /** The cart shows the request and beeps. */
    WAITING_FOR_ACCEPT,
    /** Accepted, the cart is not moving yet. */
    WAITING,
    /** The cart is moving. */
    IN_PROGRESS,
    /** The bags are on the cart. */
    CART_REACHED_GUEST,

    COMPLETED,
    CANCELLED,
    FAILED;

    public boolean isFinal() {
        return this == COMPLETED || this == CANCELLED || this == FAILED;
    }

    public boolean isAfter(RequestStatus other) {
        return ordinal() > other.ordinal();
    }

    /** The status a cart reports while it has a task. Empty for IDLE and anything unknown. */
    public static Optional<RequestStatus> fromCart(String taskStatus) {
        if (taskStatus == null) {
            return Optional.empty();
        }
        return switch (taskStatus.trim().toUpperCase(Locale.ROOT)) {
            case "WAITING_FOR_ACCEPT" -> Optional.of(WAITING_FOR_ACCEPT);
            case "WAITING" -> Optional.of(WAITING);
            case "IN_PROGRESS" -> Optional.of(IN_PROGRESS);
            case "CART_REACHED_GUEST" -> Optional.of(CART_REACHED_GUEST);
            case "COMPLETED" -> Optional.of(COMPLETED);
            default -> Optional.empty();
        };
    }
}
