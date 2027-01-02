package com.hotel.packcheck.telemetry.state;

import org.springframework.stereotype.Component;

import java.util.Map;
import java.util.Optional;
import java.util.concurrent.ConcurrentHashMap;
import java.util.function.UnaryOperator;

/**
 * Live cart state in memory, keyed by canonical cart ID. It is empty after a
 * backend restart and fills again as carts send messages.
 */
@Component
public class CartStateStore {

    private final Map<String, CartState> states = new ConcurrentHashMap<>();

    public Optional<CartState> find(String canonicalCartId) {
        return Optional.ofNullable(states.get(canonicalCartId));
    }

    public CartState update(String canonicalCartId, UnaryOperator<CartState> change) {
        return states.compute(
                canonicalCartId,
                (id, current) -> change.apply(current == null ? CartState.UNKNOWN : current)
        );
    }
}
