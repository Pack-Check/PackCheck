package com.hotel.packcheck.telemetry.state;

/**
 * The last known live state of one cart. Fields are null until the cart reports them.
 *
 * @param activeTaskId the task the cart is working on (never a rejected one)
 * @param floor        -1 = unknown
 * @param battery      percent, -1 = unknown
 * @param online       null = not known yet
 * @param updating     a firmware update is downloading or the cart is restarting for it
 * @param firmware     firmware version from the last connect message
 * @param bootedAt     when the cart started (epoch milliseconds)
 * @param updatedAt    when the last reported status happened (epoch milliseconds)
 */
public record CartState(
        String taskStatus,
        String activeTaskId,
        String occupancy,
        String motion,
        Integer floor,
        Integer battery,
        String fault,
        Boolean online,
        boolean updating,
        String firmware,
        Long bootedAt,
        Long updatedAt) {

    static final CartState UNKNOWN = new CartState(
            null, null, null, null, null, null, null, null, false, null, null, null);

    public CartState withOnline(boolean newOnline) {
        return new CartState(taskStatus, activeTaskId, occupancy, motion, floor, battery,
                fault, newOnline, updating, firmware, bootedAt, updatedAt);
    }

    public CartState withUpdating(boolean newUpdating) {
        return new CartState(taskStatus, activeTaskId, occupancy, motion, floor, battery,
                fault, online, newUpdating, firmware, bootedAt, updatedAt);
    }
}
