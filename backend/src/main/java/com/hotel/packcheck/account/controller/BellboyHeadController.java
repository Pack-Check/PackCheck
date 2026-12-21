package com.hotel.packcheck.account.controller;

import com.hotel.packcheck.account.dto.BellboyHeadRegistrationRequest;
import com.hotel.packcheck.account.dto.BellboyHeadRegistrationResponse;
import com.hotel.packcheck.account.service.BellboyHeadService;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.*;
import com.hotel.packcheck.account.dto.BellboyHeadDeleteRequest;
import com.hotel.packcheck.account.domain.Admin;
import com.hotel.packcheck.auth.security.AdminUserDetails;
import org.springframework.security.core.Authentication;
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
            @RequestBody BellboyHeadRegistrationRequest request) {

        BellboyHeadRegistrationResponse response =
                bellboyHeadService.register(request);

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