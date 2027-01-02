package com.hotel.packcheck.telemetry.handler;

import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.telemetry.firebase.FirebaseRealtimeService;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import lombok.RequiredArgsConstructor;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import org.springframework.stereotype.Component;

import java.util.HashMap;
import java.util.Map;

/** Handles {@code .../online}: sent by the cart, or by the broker when the cart vanishes. */
@Component
@RequiredArgsConstructor
public class CartOnlineHandler {

    private static final Logger log = LoggerFactory.getLogger(CartOnlineHandler.class);

    private final CartStateStore stateStore;
    private final FirebaseRealtimeService firebaseRealtimeService;

    void handle(Cart cart, CartOnlineMessage message, boolean retained) {
        if (message.online() == null) {
            log.warn("Ignored online message without a value from cart {}.", cart.getCartId());
            return;
        }

        boolean online = message.online();
        // A live "online" means the cart has just connected, so a restart for an
        // update is over. A replay says nothing about when the cart connected.
        boolean justConnected = online && !retained;

        stateStore.update(cart.getCanonicalCartId(), current ->
                justConnected
                        ? current.withOnline(true).withUpdating(false)
                        : current.withOnline(online));

        Map<String, Object> fields = new HashMap<>();
        fields.put("hotelId", cart.getHotel().getHotelId());
        fields.put("cartId", cart.getCartId());
        fields.put("online", online);
        if (justConnected) {
            fields.put("updating", false);
        }
        firebaseRealtimeService.updateCartStatus(
                cart.getHotel().getHotelId(), cart.getCartId(), fields);

        log.info("Cart {} is {}{}.", cart.getCartId(), online ? "online" : "offline",
                message.reason() == null ? "" : " (" + message.reason() + ")");
    }
}
