package com.hotel.packcheck.telemetry.event;

/**
 * A cart sent a status message. Published for other modules, so telemetry
 * does not have to know who needs it.
 *
 * @param taskId     the task this message is about. In a refusal this is the
 *                   <b>rejected</b> task, not the one the cart is working on
 * @param taskStatus the cart's current task status
 * @param refused    why the cart refused {@code taskId}, or null
 * @param occurredAt when it happened on the cart (epoch milliseconds)
 */
public record CartStatusReceived(
        Long hotelId,
        String canonicalCartId,
        String taskId,
        String taskStatus,
        String refused,
        long occurredAt) {
}
