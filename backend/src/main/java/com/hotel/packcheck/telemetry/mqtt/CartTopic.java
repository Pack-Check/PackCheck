package com.hotel.packcheck.telemetry.mqtt;

import java.util.Arrays;
import java.util.List;

/**
 * A cart topic: {@code packcheck/v1/cart/<cartId>/<channel>}.
 *
 * <p>The hotel is not part of the topic. Cart IDs are unique across all hotels,
 * so the hotel is looked up in the database.
 */
public record CartTopic(String cartId, Channel channel) {

    private static final String PREFIX = "packcheck/v1/cart/";

    public enum Channel {
        /** Backend to cart. Never retained. */
        TASK("task", false),
        /** Backend to cart. Always retained. */
        MODE("mode", false),
        /** Cart to backend: sent only when something changes. */
        STATUS("status", true),
        /** Cart or broker (Last Will) to backend. Retained. */
        ONLINE("online", true),
        /** Cart to backend: firmware update progress. Retained. */
        OTA_STATE("ota/state", true);

        private final String suffix;
        private final boolean inbound;

        Channel(String suffix, boolean inbound) {
            this.suffix = suffix;
            this.inbound = inbound;
        }
    }

    public CartTopic {
        requireValidCartId(cartId);
        if (channel == null) {
            throw new IllegalArgumentException("Topic channel must not be null.");
        }
    }

    /** The full topic name, used for publishing. */
    public String name() {
        return PREFIX + cartId + "/" + channel.suffix;
    }

    /** Topic filters the backend subscribes to: only what carts send. */
    public static List<String> subscriptions() {
        return Arrays.stream(Channel.values())
                .filter(channel -> channel.inbound)
                .map(channel -> PREFIX + "+/" + channel.suffix)
                .toList();
    }

    public static CartTopic parse(String topic) {
        if (topic == null || !topic.startsWith(PREFIX)) {
            throw new IllegalArgumentException("Unsupported MQTT topic: " + topic);
        }

        String rest = topic.substring(PREFIX.length());
        int slash = rest.indexOf('/');
        if (slash < 0) {
            throw new IllegalArgumentException("Unsupported MQTT topic: " + topic);
        }

        String suffix = rest.substring(slash + 1);
        Channel channel = Arrays.stream(Channel.values())
                .filter(candidate -> candidate.suffix.equals(suffix))
                .findFirst()
                .orElseThrow(() -> new IllegalArgumentException(
                        "Unsupported MQTT topic: " + topic));

        return new CartTopic(rest.substring(0, slash), channel);
    }

    private static void requireValidCartId(String cartId) {
        if (cartId == null || cartId.isBlank()) {
            throw new IllegalArgumentException("Cart ID must not be empty.");
        }
        for (int i = 0; i < cartId.length(); i++) {
            char ch = cartId.charAt(i);
            if (Character.isWhitespace(ch) || Character.isISOControl(ch)
                    || ch == '/' || ch == '+' || ch == '#') {
                throw new IllegalArgumentException(
                        "Cart ID contains invalid MQTT characters: " + cartId);
            }
        }
    }
}
