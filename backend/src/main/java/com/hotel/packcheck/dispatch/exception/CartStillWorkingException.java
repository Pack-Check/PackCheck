package com.hotel.packcheck.dispatch.exception;

/** Staff may not mark a request as done while the cart can still do it itself. */
public class CartStillWorkingException extends RuntimeException {

    public CartStillWorkingException() {
        super("The cart is online and will complete this request itself.");
    }
}
