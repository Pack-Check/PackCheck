package com.hotel.packcheck.account.controller;

import com.hotel.packcheck.account.domain.Admin;
import com.hotel.packcheck.account.dto.BellboyHeadDeleteRequest;
import com.hotel.packcheck.account.dto.BellboyHeadRegistrationRequest;
import com.hotel.packcheck.account.dto.BellboyHeadRegistrationResponse;
import com.hotel.packcheck.account.exception.BellboyHeadAlreadyExistsException;
import com.hotel.packcheck.account.service.BellboyHeadService;
import com.hotel.packcheck.auth.security.AdminUserDetails;
import com.hotel.packcheck.hotel.domain.Hotel;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.security.core.Authentication;
import org.springframework.web.bind.annotation.*;
@RestController
@RequestMapping("/bellboy-head")
public class BellboyHeadController {

    private final BellboyHeadService bellboyHeadService;

    public BellboyHeadController(
            BellboyHeadService bellboyHeadService) {

        this.bellboyHeadService =
                bellboyHeadService;
    }

    @PostMapping("/register")
    public ResponseEntity<BellboyHeadRegistrationResponse> register(
            Authentication authentication,
            @RequestBody(required = false) BellboyHeadRegistrationRequest request) {

        if (authentication == null || !authentication.isAuthenticated()) {
            return ResponseEntity.status(HttpStatus.UNAUTHORIZED).build();
        }

        if (!(authentication.getPrincipal() instanceof AdminUserDetails adminUserDetails)) {
            return ResponseEntity.status(HttpStatus.FORBIDDEN).build();
        }

        Admin admin = adminUserDetails.getAdmin();
        Hotel hotel = admin != null ? admin.getHotel() : null;

        if (hotel == null || hotel.getHotelId() == null) {
            return ResponseEntity.status(HttpStatus.FORBIDDEN).build();
        }

        if (request != null
                && request.getHotelName() != null
                && !request.getHotelName().isBlank()
                && !request.getHotelName().trim().equalsIgnoreCase(hotel.getHotelName())) {

            return ResponseEntity.status(HttpStatus.FORBIDDEN).build();
        }

        BellboyHeadRegistrationResponse response;
        try {
            response = bellboyHeadService.register(hotel.getHotelId());
        } catch (BellboyHeadAlreadyExistsException exception) {
            return ResponseEntity
                    .status(HttpStatus.CONFLICT)
                    .build();
        }

        return ResponseEntity.ok(response);
    }

    @DeleteMapping
    public ResponseEntity<Void> delete(
            Authentication authentication,
            @RequestBody BellboyHeadDeleteRequest request) {

        AdminUserDetails adminUserDetails =
                (AdminUserDetails) authentication.getPrincipal();

        Admin admin =
                adminUserDetails.getAdmin();

        Long hotelId =
                admin.getHotel().getHotelId();

        bellboyHeadService.deleteBellboyHead(
                request.getLoginId(),
                hotelId
        );

        return ResponseEntity.noContent().build();
    }
}