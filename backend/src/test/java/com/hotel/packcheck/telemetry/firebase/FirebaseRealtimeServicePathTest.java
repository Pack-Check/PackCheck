package com.hotel.packcheck.telemetry.firebase;

import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;

class FirebaseRealtimeServicePathTest {

    @Test
    void validatesHotelKeyAndCartKeyForNamespacedRtdbPaths() {
        assertEquals("7", FirebaseRealtimeService.validateHotelKey(7L));
        assertEquals("CRT-01", FirebaseRealtimeService.validateCartKey(" CRT-01 "));

        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateHotelKey(null));
        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateHotelKey(0L));
        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateHotelKey(-1L));

        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateCartKey(null));
        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateCartKey("  "));
        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateCartKey("CRT/01"));
        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateCartKey("CRT.01"));
        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateCartKey("CRT#01"));
        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateCartKey("CRT$01"));
        assertThrows(IllegalArgumentException.class, () -> FirebaseRealtimeService.validateCartKey("CRT[01]"));
    }
}
