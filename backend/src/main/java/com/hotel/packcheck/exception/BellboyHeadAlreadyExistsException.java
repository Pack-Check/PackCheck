package com.hotel.packcheck.exception;

public class BellboyHeadAlreadyExistsException extends RuntimeException {

    public BellboyHeadAlreadyExistsException(String message) {
        super(message);
    }

    public BellboyHeadAlreadyExistsException(String message, Throwable cause) {
        super(message, cause);
    }
}
