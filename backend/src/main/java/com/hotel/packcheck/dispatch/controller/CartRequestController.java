package com.hotel.packcheck.dispatch.controller;

import com.hotel.packcheck.auth.security.CurrentUser;
import com.hotel.packcheck.dispatch.dto.CartRequestResponse;
import com.hotel.packcheck.dispatch.exception.CartStillWorkingException;
import com.hotel.packcheck.dispatch.exception.RequestAlreadyEndedException;
import com.hotel.packcheck.dispatch.service.CartRequestService;
import com.hotel.packcheck.hotel.domain.Hotel;
import lombok.RequiredArgsConstructor;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.security.core.Authentication;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

import java.util.Optional;
import java.util.function.Function;
import java.util.function.Supplier;

/** The saved requests of the signed-in user's hotel (admin and bell desk). */
@RestController
@RequestMapping("/packcheck/requests")
@RequiredArgsConstructor
public class CartRequestController {

    private final CartRequestService service;

    @GetMapping
    public ResponseEntity<?> list(Authentication authentication) {
        return forHotel(authentication, hotelId -> ResponseEntity.ok(service.list(hotelId)));
    }

    @PostMapping("/{id}/cancel")
    public ResponseEntity<?> cancel(Authentication authentication, @PathVariable Long id) {
        return forHotel(authentication, hotelId -> ended(() -> service.cancel(id, hotelId)));
    }

    @PostMapping("/{id}/complete")
    public ResponseEntity<?> complete(Authentication authentication, @PathVariable Long id) {
        return forHotel(authentication, hotelId -> ended(() -> service.complete(id, hotelId)));
    }

    private static ResponseEntity<?> forHotel(
            Authentication authentication, Function<Long, ResponseEntity<?>> action) {
        Optional<Hotel> hotel = CurrentUser.hotel(authentication);
        if (hotel.isEmpty()) {
            return ResponseEntity.status(HttpStatus.FORBIDDEN).body("Access denied.");
        }
        return action.apply(hotel.get().getHotelId());
    }

    private static ResponseEntity<?> ended(
            Supplier<Optional<CartRequestResponse>> action) {
        try {
            Optional<CartRequestResponse> request = action.get();
            if (request.isEmpty()) {
                return ResponseEntity.status(HttpStatus.NOT_FOUND).body("Request not found.");
            }
            return ResponseEntity.ok(request.get());
        } catch (RequestAlreadyEndedException | CartStillWorkingException exception) {
            return ResponseEntity.status(HttpStatus.CONFLICT).body(exception.getMessage());
        }
    }
}
