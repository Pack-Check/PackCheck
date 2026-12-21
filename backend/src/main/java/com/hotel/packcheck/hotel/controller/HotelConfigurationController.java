package com.hotel.packcheck.hotel.controller;

import com.hotel.packcheck.hotel.dto.HotelConfigurationRequest;
import com.hotel.packcheck.hotel.dto.HotelConfigurationResponse;
import com.hotel.packcheck.hotel.dto.HotelDetailsUpdateRequest;
import com.hotel.packcheck.auth.security.AdminUserDetails;
import com.hotel.packcheck.hotel.service.HotelConfigurationService;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.security.core.Authentication;
import org.springframework.web.bind.annotation.*;
import com.hotel.packcheck.auth.security.CurrentUser;
import com.hotel.packcheck.hotel.domain.Hotel;
import java.util.Optional;

@RestController
@RequestMapping("/packcheck/configuration")
public class HotelConfigurationController {

    private final HotelConfigurationService hotelConfigurationService;

    public HotelConfigurationController(
            HotelConfigurationService hotelConfigurationService) {

        this.hotelConfigurationService = hotelConfigurationService;
    }

    @GetMapping("/current")
    public ResponseEntity<HotelConfigurationResponse> getCurrentHotelDetails(
            Authentication authentication) {

        Optional<Hotel> currentHotel = CurrentUser.hotel(authentication);

        if (currentHotel.isEmpty()) {

            return ResponseEntity.status(HttpStatus.FORBIDDEN).build();
        }

        Long hotelId = currentHotel.get().getHotelId();

        return ResponseEntity.ok(
                hotelConfigurationService.getHotelDetails(hotelId)
        );
    }

    @PostMapping
    public ResponseEntity<HotelConfigurationResponse> configureHotel(
            @RequestBody HotelConfigurationRequest request) {

        HotelConfigurationResponse response =
                hotelConfigurationService.configureHotel(request);

        return ResponseEntity
                .status(HttpStatus.CREATED)
                .body(response);
    }
    @PatchMapping
    public ResponseEntity<HotelConfigurationResponse> updateHotelDetails(
            Authentication authentication,
            @RequestBody HotelDetailsUpdateRequest request) {

        AdminUserDetails adminUserDetails =
                (AdminUserDetails) authentication.getPrincipal();

        Long hotelId =
                adminUserDetails
                        .getAdmin()
                        .getHotel()
                        .getHotelId();

        HotelConfigurationResponse response =
                hotelConfigurationService.updateHotelDetails(
                        hotelId,
                        request
                );

        return ResponseEntity.ok(response);
    }
}