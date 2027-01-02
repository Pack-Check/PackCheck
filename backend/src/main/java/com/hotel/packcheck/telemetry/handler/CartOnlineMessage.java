package com.hotel.packcheck.telemetry.handler;

import com.fasterxml.jackson.annotation.JsonIgnoreProperties;

/**
 * Payload of {@code .../online}.
 *
 * @param reason "update" when the cart goes offline to restart for an update
 */
@JsonIgnoreProperties(ignoreUnknown = true)
public record CartOnlineMessage(Boolean online, String reason) {
}
