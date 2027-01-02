package com.hotel.packcheck.cart.event;

/** A cart was removed from its hotel. Published inside the removal's transaction. */
public record CartRemoved(Long hotelId, String canonicalCartId) {
}
