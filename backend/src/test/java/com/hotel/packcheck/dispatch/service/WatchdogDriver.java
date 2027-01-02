package com.hotel.packcheck.dispatch.service;

import org.springframework.boot.test.context.TestComponent;

import java.time.Duration;
import java.time.Instant;

/** Lets tests run the watchdog at a chosen time instead of waiting for it. */
@TestComponent
public class WatchdogDriver {

    private final CartRequestWatchdog watchdog;

    WatchdogDriver(CartRequestWatchdog watchdog) {
        this.watchdog = watchdog;
    }

    public void checkAfter(Duration fromNow) {
        watchdog.check(Instant.now().plus(fromNow));
    }

    /** A new backend does not know whether the old one left active requests. */
    public void restarted() {
        watchdog.requestStarted();
    }

    public void deleteOld() {
        watchdog.deleteOld();
    }
}
