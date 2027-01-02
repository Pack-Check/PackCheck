package com.hotel.packcheck.dispatch.exception;

import com.hotel.packcheck.dispatch.domain.RequestStatus;

public class RequestAlreadyEndedException extends RuntimeException {

    public RequestAlreadyEndedException(RequestStatus status) {
        super("This request has already ended (" + status + ").");
    }
}
