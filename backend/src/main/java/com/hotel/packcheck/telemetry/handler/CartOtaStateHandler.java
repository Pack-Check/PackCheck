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

/** Handles {@code .../ota/state}: whether the cart is busy with a firmware update. */
@Component
@RequiredArgsConstructor
public class CartOtaStateHandler {

    private static final Logger log = LoggerFactory.getLogger(CartOtaStateHandler.class);

    private final CartStateStore stateStore;
    private final FirebaseRealtimeService firebaseRealtimeService;

    void handle(Cart cart, CartOtaStateMessage message, boolean retained) {
        if (retained) {
            return; // the result of some earlier update, possibly long finished
        }

        boolean updating = message.isUpdating();
        stateStore.update(cart.getCanonicalCartId(), current -> current.withUpdating(updating));

        Map<String, Object> fields = new HashMap<>();
        fields.put("hotelId", cart.getHotel().getHotelId());
        fields.put("cartId", cart.getCartId());
        fields.put("updating", updating);
        firebaseRealtimeService.updateCartStatus(
                cart.getHotel().getHotelId(), cart.getCartId(), fields);

        log.info("Cart {} firmware update: {} (version {}).",
                cart.getCartId(), message.state(), message.version());
    }
}
