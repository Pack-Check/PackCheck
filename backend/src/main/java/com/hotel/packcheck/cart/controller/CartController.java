package com.hotel.packcheck.cart.controller;

import com.hotel.packcheck.cart.dto.CartRegistrationRequest;
import com.hotel.packcheck.cart.dto.CartResponse;
import com.hotel.packcheck.account.domain.Admin;
import com.hotel.packcheck.account.domain.BellboyHead;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.auth.security.AdminUserDetails;
import com.hotel.packcheck.cart.service.CartService;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.security.core.Authentication;
import org.springframework.web.bind.annotation.*;
import com.hotel.packcheck.cart.dto.CartCountResponse;
import com.hotel.packcheck.cart.dto.CartModeRequest;

import java.util.List;
import com.hotel.packcheck.auth.security.CurrentUser;
import java.util.Optional;

@RestController
@RequestMapping("/packcheck/carts")
public class CartController {

    private final CartService cartService;

    public CartController(CartService cartService) {
        this.cartService = cartService;
    }

    @PostMapping
    public ResponseEntity<CartResponse> addCart(
            Authentication authentication,
            @RequestBody CartRegistrationRequest request) {

        AdminUserDetails adminUserDetails =
                (AdminUserDetails) authentication.getPrincipal();

        Admin admin = adminUserDetails.getAdmin();

        Hotel hotel = admin.getHotel();

        CartResponse response = cartService.addCart(
                request.getCartId(),
                hotel
        );

        return ResponseEntity
                .status(HttpStatus.CREATED)
                .body(response);
    }

    @GetMapping
    public ResponseEntity<List<CartResponse>> getCarts(
            Authentication authentication) {

        Optional<Hotel> currentHotel = CurrentUser.hotel(authentication);

        if (currentHotel.isEmpty()) {

            return ResponseEntity
                    .status(HttpStatus.FORBIDDEN)
                    .build();
        }

        Long hotelId = currentHotel.get().getHotelId();

        List<CartResponse> carts =
                cartService.getCartsByHotel(hotelId);

        return ResponseEntity.ok(carts);
    }
    @GetMapping("/active/count")
    public ResponseEntity<CartCountResponse> getCartCounts(
            Authentication authentication) {

        Optional<Hotel> currentHotel = CurrentUser.hotel(authentication);

        if (currentHotel.isEmpty()) {

            return ResponseEntity
                    .status(HttpStatus.FORBIDDEN)
                    .build();
        }

        Long hotelId = currentHotel.get().getHotelId();

        CartCountResponse response =
                cartService.getCartCounts(hotelId);

        return ResponseEntity.ok(response);
    }

    @DeleteMapping
    public ResponseEntity<Void> removeCart(
            Authentication authentication,
            @RequestBody CartRegistrationRequest request) {

        AdminUserDetails adminUserDetails =
                (AdminUserDetails) authentication.getPrincipal();

        Admin admin = adminUserDetails.getAdmin();

        Long hotelId =
                admin.getHotel().getHotelId();

        cartService.removeCart(
                request.getCartId(),
                hotelId
        );

        return ResponseEntity
                .noContent()
                .build();
    }
    @PatchMapping("/mode")
    public ResponseEntity<Void> updateCartMode(
            Authentication authentication,
            @RequestBody CartModeRequest request) {

        AdminUserDetails adminUserDetails =
                (AdminUserDetails) authentication.getPrincipal();

        Admin admin = adminUserDetails.getAdmin();

        Long hotelId =
                admin.getHotel().getHotelId();

        cartService.updateCartMode(
                request.getCartId(),
                hotelId,
                request.getMode()
        );

        return ResponseEntity.noContent().build();
    }
}