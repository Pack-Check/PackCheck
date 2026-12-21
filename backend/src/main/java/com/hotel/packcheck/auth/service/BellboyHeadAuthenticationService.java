package com.hotel.packcheck.auth.service;

import com.hotel.packcheck.auth.dto.BellboyHeadLoginRequest;
import com.hotel.packcheck.auth.dto.BellboyHeadLoginResponse;
import com.hotel.packcheck.account.domain.BellboyHead;
import com.hotel.packcheck.account.domain.BellboyHeadRepository;
import com.hotel.packcheck.auth.security.JwtUtility;
import org.springframework.security.authentication.AuthenticationManager;
import org.springframework.security.authentication.UsernamePasswordAuthenticationToken;
import org.springframework.security.core.Authentication;
import org.springframework.stereotype.Service;

@Service
public class BellboyHeadAuthenticationService {

    private final AuthenticationManager authenticationManager;
    private final BellboyHeadRepository bellboyHeadRepository;
    private final JwtUtility jwtUtility;

    public BellboyHeadAuthenticationService(
            AuthenticationManager authenticationManager,
            BellboyHeadRepository bellboyHeadRepository,
            JwtUtility jwtUtility) {

        this.authenticationManager = authenticationManager;
        this.bellboyHeadRepository = bellboyHeadRepository;
        this.jwtUtility = jwtUtility;
    }

    public BellboyHeadLoginResponse login(
            BellboyHeadLoginRequest request) {

        Authentication authentication =
                authenticationManager.authenticate(
                        new UsernamePasswordAuthenticationToken(
                                request.getLoginId(),
                                request.getPassword()
                        )
                );

        BellboyHead bellboyHead =
                bellboyHeadRepository
                        .findByLoginIdWithHotel(authentication.getName())
                        .orElseThrow(() ->
                                new RuntimeException(
                                        "Bellboy Head not found."
                                )
                        );

        String token =
                jwtUtility.generateToken(
                        authentication.getName()
                );

        return new BellboyHeadLoginResponse(
                token,
                "Bellboy Head",
                bellboyHead.getHotel().getHotelName(),
                bellboyHead.getHotel().getHotelId()
        );
    }
}
