package com.hotel.packcheck.dispatch.service;

import com.hotel.packcheck.common.config.MqttConfig;
import com.hotel.packcheck.dispatch.domain.CartRequest;
import com.hotel.packcheck.dispatch.domain.FailureReason;
import com.hotel.packcheck.dispatch.domain.RequestStatus;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import lombok.RequiredArgsConstructor;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.scheduling.annotation.Scheduled;
import org.springframework.stereotype.Component;

import java.time.Duration;
import java.time.Instant;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.TimeUnit;

/** Ends requests that no cart message will end, and deletes old ones. */
@Component
@RequiredArgsConstructor
public class CartRequestWatchdog {

    private static final Logger log = LoggerFactory.getLogger(CartRequestWatchdog.class);

    /** The cart beeps this long; the request ends with it. */
    static final Duration ACCEPT_TIME = Duration.ofMinutes(1);
    /** A COMPLETED that waited on an offline cart can arrive just after its first IDLE. */
    static final Duration IDLE_GRACE = Duration.ofSeconds(15);
    /** An ACCEPT that waited on an offline cart needs a moment after it is back. */
    static final Duration BACK_ONLINE_GRACE = Duration.ofSeconds(10);
    /** The sending thread ends a SENT request itself; this is for a backend that crashed. */
    static final Duration SENT_GRACE = Duration.ofSeconds(10);
    static final Duration KEEP_ENDED = Duration.ofDays(30);

    private final CartRequestStore store;
    private final CartStateStore cartStates;
    private final MqttService mqttService;
    private final MqttConfig mqttConfig;

    /** When each cart was last seen offline while a request waited for ACCEPT. */
    private final Map<String, Instant> lastSeenOffline = new ConcurrentHashMap<>();

    /**
     * With no active request the database is left alone, so a serverless
     * database can go to sleep. True at the start: a restart may find some.
     */
    private volatile boolean mayHaveActive = true;

    void requestStarted() {
        mayHaveActive = true;
    }

    @Scheduled(initialDelay = 15, fixedDelay = 5, timeUnit = TimeUnit.SECONDS)
    void check() {
        check(Instant.now());
    }

    void check(Instant now) {
        if (!mayHaveActive) {
            return;
        }
        // Before reading: a request saved after the read switches it on again
        mayHaveActive = false;
        List<CartRequest> active;
        try {
            active = store.findActive();
        } catch (RuntimeException exception) {
            mayHaveActive = true;
            throw exception;
        }

        if (active.isEmpty()) {
            lastSeenOffline.clear();
            return;
        }
        mayHaveActive = true;

        for (CartRequest request : active) {
            try {
                check(request, now);
            } catch (RuntimeException exception) {
                log.error("Request {} could not be checked.", request.getRequestId(), exception);
            }
        }
    }

    private void check(CartRequest request, Instant now) {
        if (request.getIdleSince() != null) {
            if (store.failIfIdleSince(request.getRequestId(), now.minus(IDLE_GRACE), now)) {
                log.warn("Cart {} lost request {}.", request.getCartId(), request.getRequestId());
            }
            return;
        }

        switch (request.getStatus()) {
            case SENT -> {
                Duration limit = Duration.ofMillis(mqttConfig.getTaskAckTimeoutMs()).plus(SENT_GRACE);
                if (isOlder(request, limit, now)) {
                    failAndCancel(request, FailureReason.NO_ANSWER, now);
                }
            }
            case WAITING_FOR_ACCEPT -> {
                if (isOlder(request, ACCEPT_TIME, now) && !isOrWasJustOffline(request.getCartId(), now)) {
                    failAndCancel(request, FailureReason.NOT_ACCEPTED, now);
                }
            }
            default -> {
                // Accepted: it takes as long as it takes
            }
        }
    }

    private void failAndCancel(CartRequest request, FailureReason reason, Instant now) {
        if (store.failIfStill(request.getRequestId(), request.getStatus(), reason, now)) {
            log.info("Request {} on cart {} ended: {}.",
                    request.getRequestId(), request.getCartId(), reason);
            mqttService.publishCancel(request.getCartId(), request.getTaskId());
        }
    }

    private static boolean isOlder(CartRequest request, Duration limit, Instant now) {
        return !request.getStatusChangedAt().plus(limit).isAfter(now);
    }

    private boolean isOrWasJustOffline(String cartId, Instant now) {
        String cart = cartId.trim().toUpperCase(Locale.ROOT);
        boolean offline = cartStates.find(cart)
                .map(state -> Boolean.FALSE.equals(state.online()))
                .orElse(false);
        if (offline) {
            lastSeenOffline.put(cart, now);
            return true;
        }
        Instant seen = lastSeenOffline.get(cart);
        if (seen != null && seen.plus(BACK_ONLINE_GRACE).isAfter(now)) {
            return true;
        }
        lastSeenOffline.remove(cart);
        return false;
    }

    @Scheduled(initialDelay = 1, fixedDelay = 24 * 60, timeUnit = TimeUnit.MINUTES)
    void deleteOld() {
        int deleted = store.deleteEndedBefore(Instant.now().minus(KEEP_ENDED));
        if (deleted > 0) {
            log.info("Deleted {} requests that ended more than {} days ago.", deleted, KEEP_ENDED.toDays());
        }
    }
}
