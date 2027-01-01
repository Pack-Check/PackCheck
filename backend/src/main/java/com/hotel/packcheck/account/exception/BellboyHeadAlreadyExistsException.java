package com.hotel.packcheck.account.exception;

public class BellboyHeadAlreadyExistsException extends RuntimeException {

    public BellboyHeadAlreadyExistsException(String message) {
        super(message);
    }

    public BellboyHeadAlreadyExistsException(String message, Throwable cause) {
        super(message, cause);
    }
}
