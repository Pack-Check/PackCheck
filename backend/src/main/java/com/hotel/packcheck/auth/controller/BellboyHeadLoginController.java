package com.hotel.packcheck.auth.controller;

import com.hotel.packcheck.auth.dto.BellboyHeadLoginRequest;
import com.hotel.packcheck.auth.dto.BellboyHeadLoginResponse;
import com.hotel.packcheck.auth.service.BellboyHeadAuthenticationService;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

/**
 * Bellboy head login. Same path as before ({@code POST /bellboy-head/login});
 * registration and deletion stay in the account module's BellboyHeadController.
 */
@RestController
@RequestMapping("/bellboy-head")
public class BellboyHeadLoginController {

    private final BellboyHeadAuthenticationService bellboyHeadAuthenticationService;

    public BellboyHeadLoginController(
            BellboyHeadAuthenticationService bellboyHeadAuthenticationService) {

        this.bellboyHeadAuthenticationService =
                bellboyHeadAuthenticationService;
    }

    @PostMapping("/login")
    public ResponseEntity<BellboyHeadLoginResponse> login(
            @RequestBody BellboyHeadLoginRequest request) {

        BellboyHeadLoginResponse response =
                bellboyHeadAuthenticationService.login(request);

        return ResponseEntity.ok(response);
    }
}
