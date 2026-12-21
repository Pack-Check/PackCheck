package com.hotel.packcheck.telemetry.state;

import org.springframework.stereotype.Service;

import java.util.Locale;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

@Service
public class CartFloorStateService {

    private final Map<String, Integer> lastKnownFloors =
            new ConcurrentHashMap<>();

    public boolean hasFloorChanged(
            Long hotelId,
            String cartId,
            Integer floor) {

        if (floor == null) {
            return false;
        }

        String key = stateKey(hotelId, cartId);
        Integer previousFloor = lastKnownFloors.get(key);

        if (floor.equals(previousFloor)) {
            return false;
        }

        lastKnownFloors.put(key, floor);

        return true;
    }

    public Integer getLastKnownFloor(Long hotelId, String cartId) {
        return lastKnownFloors.get(stateKey(hotelId, cartId));
    }

    private String stateKey(Long hotelId, String cartId) {
        if (hotelId == null || hotelId <= 0) {
            throw new IllegalArgumentException("Hotel ID must be a positive number.");
        }
        if (cartId == null || cartId.isBlank()) {
            throw new IllegalArgumentException("Cart ID must not be empty.");
        }
        return hotelId + ":" + cartId.trim().toUpperCase(Locale.ROOT);
    }
}