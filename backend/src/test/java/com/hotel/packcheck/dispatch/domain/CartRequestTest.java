package com.hotel.packcheck.dispatch.domain;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.EnumSource;

import java.time.Instant;
import java.util.Optional;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

class CartRequestTest {

    private static final Instant T0 = Instant.parse("2027-01-02T10:00:00Z");

    private final CartRequest request =
            new CartRequest(1L, " crt-10 ", "T-1", 2, "215", TaskType.CHECK_IN, T0);

    @Test
    void normalJobKeepsTheTimeOfEveryStep() {
        assertEquals(RequestStatus.SENT, request.getStatus());
        assertEquals("CRT-10", request.getActiveCartId());

        request.advanceTo(RequestStatus.WAITING_FOR_ACCEPT, T0.plusSeconds(2));
        request.advanceTo(RequestStatus.WAITING, T0.plusSeconds(20));
        request.advanceTo(RequestStatus.IN_PROGRESS, T0.plusSeconds(40));
        request.advanceTo(RequestStatus.CART_REACHED_GUEST, T0.plusSeconds(240));
        request.advanceTo(RequestStatus.COMPLETED, T0.plusSeconds(540));

        assertEquals(RequestStatus.COMPLETED, request.getStatus());
        assertEquals(T0.plusSeconds(20), request.getAcceptedAt());
        assertEquals(T0.plusSeconds(40), request.getStartedAt());
        assertEquals(T0.plusSeconds(240), request.getReachedGuestAt());
        assertEquals(T0.plusSeconds(540), request.getEndedAt());
        assertNull(request.getActiveCartId(), "the cart is free again");
        assertNull(request.getFailureReason());
    }

    @Test
    void aStepCanBeSkippedButNeverUndone() {
        request.advanceTo(RequestStatus.WAITING, T0.plusSeconds(5));
        request.advanceTo(RequestStatus.CART_REACHED_GUEST, T0.plusSeconds(6));
        request.advanceTo(RequestStatus.IN_PROGRESS, T0.plusSeconds(7));
        request.advanceTo(RequestStatus.CART_REACHED_GUEST, T0.plusSeconds(8));

        assertEquals(RequestStatus.CART_REACHED_GUEST, request.getStatus());
        assertEquals(T0.plusSeconds(6), request.getReachedGuestAt());
        assertNull(request.getStartedAt());
    }

    @Test
    void anEndedRequestDoesNotStartAgain() {
        request.fail(FailureReason.NOT_ACCEPTED, T0.plusSeconds(60));
        request.advanceTo(RequestStatus.WAITING, T0.plusSeconds(61));

        assertFalse(request.isActive());
        assertEquals(RequestStatus.FAILED, request.getStatus());
        assertEquals(FailureReason.NOT_ACCEPTED, request.getFailureReason());
    }

    @Test
    void idleAndUnknownWordsAreNotAStatus() {
        assertEquals(Optional.empty(), RequestStatus.fromCart("IDLE"));
        assertEquals(Optional.empty(), RequestStatus.fromCart(null));
        assertEquals(Optional.empty(), RequestStatus.fromCart("SENT"));
        assertEquals(Optional.of(RequestStatus.WAITING), RequestStatus.fromCart("waiting"));
    }

    @ParameterizedTest
    @EnumSource(RequestStatus.class)
    void everyWordFitsItsColumn(RequestStatus status) {
        assertTrue(status.name().length() <= 32);
        for (FailureReason reason : FailureReason.values()) {
            assertTrue(reason.name().length() <= 32);
        }
    }
}
