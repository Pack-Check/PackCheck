package com.hotel.packcheck.dispatch.domain;

/** Why a request ended as {@link RequestStatus#FAILED}. */
public enum FailureReason {

    /** The message could not be handed to the broker. */
    NOT_SENT,
    /** The cart did not answer in time. */
    NO_ANSWER,
    /** The cart beeped, but nobody pressed ACCEPT in time. */
    NOT_ACCEPTED,

    OFFLINE,
    BUSY,
    /** No task, but there is already luggage on the cart. */
    OCCUPIED,
    NOT_READY,
    MAINTENANCE,
    UPDATING,
    /** The cart reports a sensor problem or is calibrating. */
    FAULT,
    /** The cart refused for a reason this backend does not know. */
    REFUSED,

    /** The cart went idle without completing the task, for example after a restart. */
    TASK_LOST,
    CART_REMOVED;

    /** The cart's own word in a refusal. */
    public static FailureReason fromRefusal(String refused) {
        return switch (refused) {
            case "BUSY" -> BUSY;
            case "NOT_READY" -> NOT_READY;
            case "MAINTENANCE" -> MAINTENANCE;
            case "UPDATING" -> UPDATING;
            default -> REFUSED;
        };
    }
}
