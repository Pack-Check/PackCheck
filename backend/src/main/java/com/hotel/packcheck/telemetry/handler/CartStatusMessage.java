package com.hotel.packcheck.telemetry.handler;

import com.fasterxml.jackson.annotation.JsonIgnoreProperties;

/**
 * Payload of {@code .../status} (documentation/mqtt-contract.md).
 *
 * @param taskId  absent when the cart has no task; the rejected task in a refusal
 * @param floor   -1 = unknown
 * @param battery percent, -1 = unknown
 * @param refused only in the one message sent after a refused task
 * @param fw      firmware version, only in the first status after a connect
 * @param rssi    Wi-Fi signal, only in the first status after a connect
 * @param up      seconds since the cart started, only in the first status after a connect
 * @param ago     seconds since the event, only for events queued while offline
 */
@JsonIgnoreProperties(ignoreUnknown = true)
public record CartStatusMessage(
        String taskStatus,
        String taskId,
        String occupancy,
        String motion,
        Integer floor,
        Integer battery,
        String fault,
        String refused,
        String fw,
        Integer rssi,
        Long up,
        Long ago) {

    /** The first status after the cart connected to the broker. */
    boolean isConnectMessage() {
        return up != null;
    }
}
