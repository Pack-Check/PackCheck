package com.hotel.packcheck.dispatch.dto;

import com.hotel.packcheck.dispatch.domain.CartRequest;
import com.hotel.packcheck.dispatch.domain.FailureReason;
import com.hotel.packcheck.dispatch.domain.RequestStatus;
import com.hotel.packcheck.dispatch.domain.TaskType;

import java.time.Instant;

/** @param reason only for FAILED. Times are UTC and null when the step has not happened. */
public record CartRequestResponse(
        Long id,
        String cartId,
        int floor,
        String room,
        TaskType taskType,
        RequestStatus status,
        FailureReason reason,
        Instant createdAt,
        Instant acceptedAt,
        Instant startedAt,
        Instant reachedGuestAt,
        Instant endedAt) {

    public static CartRequestResponse from(CartRequest request) {
        return new CartRequestResponse(
                request.getRequestId(),
                request.getCartId(),
                request.getRequestedFloor(),
                request.getRequestedRoom(),
                request.getTaskType(),
                request.getStatus(),
                request.getFailureReason(),
                request.getCreatedAt(),
                request.getAcceptedAt(),
                request.getStartedAt(),
                request.getReachedGuestAt(),
                request.getEndedAt()
        );
    }
}
