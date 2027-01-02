package com.hotel.packcheck.telemetry.firebase;

import com.google.api.core.ApiFuture;
import com.google.firebase.FirebaseApp;
import com.google.firebase.database.DatabaseReference;
import com.google.firebase.database.FirebaseDatabase;
import org.springframework.stereotype.Service;

import java.util.Map;

@Service
public class FirebaseRealtimeService {

    private final DatabaseReference cartStatusReference;

    public FirebaseRealtimeService(FirebaseApp firebaseApp) {

        FirebaseDatabase firebaseDatabase =
                FirebaseDatabase.getInstance(firebaseApp);

        this.cartStatusReference =
                firebaseDatabase.getReference("cartStatus");
    }

    public ApiFuture<Void> updateCartStatus(
            Long hotelId,
            String cartId,
            Map<String, Object> status) {

        String hotelKey = validateHotelKey(hotelId);
        String cartKey = validateCartKey(cartId);

        return cartStatusReference
                .child(hotelKey)
                .child(cartKey)
                .updateChildrenAsync(status);
    }

    static String validateHotelKey(Long hotelId) {
        if (hotelId == null || hotelId <= 0) {
            throw new IllegalArgumentException("Hotel ID must be a positive number.");
        }
        return String.valueOf(hotelId);
    }

    static String validateCartKey(String cartId) {
        if (cartId == null || cartId.isBlank()) {
            throw new IllegalArgumentException("Cart ID must not be empty.");
        }
        String trimmed = cartId.trim();
        for (int i = 0; i < trimmed.length(); i++) {
            char ch = trimmed.charAt(i);
            if (Character.isWhitespace(ch) || Character.isISOControl(ch)
                    || ch == '.' || ch == '#' || ch == '$'
                    || ch == '[' || ch == ']' || ch == '/') {
                throw new IllegalArgumentException(
                        "Cart ID contains invalid Firebase path characters."
                );
            }
        }
        return trimmed;
    }
}