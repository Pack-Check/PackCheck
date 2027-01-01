package com.hotel.packcheck.telemetry.handler;

import com.fasterxml.jackson.annotation.JsonIgnoreProperties;

/** Payload of {@code .../ota/state}. Only the fields the backend uses. */
@JsonIgnoreProperties(ignoreUnknown = true)
public record CartOtaStateMessage(String state, String version) {

    /** The cart cannot take tasks in these two states. */
    boolean isUpdating() {
        return "DOWNLOADING".equals(state) || "REBOOTING".equals(state);
    }
}
