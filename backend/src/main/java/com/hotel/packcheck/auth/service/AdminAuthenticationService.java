package com.hotel.packcheck.auth.service;

import com.hotel.packcheck.auth.dto.AdminLoginRequest;
import com.hotel.packcheck.auth.dto.AdminLoginResponse;
import com.hotel.packcheck.account.domain.Admin;
import com.hotel.packcheck.account.domain.AdminRepository;
import com.hotel.packcheck.auth.security.JwtUtility;
import org.springframework.security.authentication.AuthenticationManager;
import org.springframework.security.authentication.UsernamePasswordAuthenticationToken;
import org.springframework.stereotype.Service;

@Service
public class AdminAuthenticationService {

    private final AuthenticationManager authenticationManager;
    private final AdminRepository adminRepository;
    private final JwtUtility jwtUtility;

    public AdminAuthenticationService(
            AuthenticationManager authenticationManager,
            AdminRepository adminRepository,
            JwtUtility jwtUtility) {

        this.authenticationManager = authenticationManager;
        this.adminRepository = adminRepository;
        this.jwtUtility = jwtUtility;
    }

    public AdminLoginResponse login(AdminLoginRequest request) {

        authenticationManager.authenticate(
                new UsernamePasswordAuthenticationToken(
                        request.getEmail(),
                        request.getPassword()
                )
        );

        Admin admin = adminRepository.findByEmailWithHotel(request.getEmail())
                .orElseThrow(() ->
                        new RuntimeException("Admin not found.")
                );

        String token = jwtUtility.generateToken(
                admin.getEmail()
        );

        return new AdminLoginResponse(
                token,
                admin.getName(),
                admin.getHotel().getHotelName(),
                admin.getHotel().getHotelId()
        );
    }
}