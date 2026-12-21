package com.hotel.packcheck.auth.security;

import com.hotel.packcheck.hotel.domain.Hotel;
import org.springframework.security.core.Authentication;

import java.util.Optional;

/**
 * Resolves the hotel of the signed-in user (admin or bellboy head).
 *
 * <p>Replaces the per-controller {@code instanceof AdminUserDetails /
 * BellboyHeadUserDetails} checks. An empty result means the principal is
 * neither, and callers answer 403 as before.
 */
public final class CurrentUser {

    private CurrentUser() {
    }

    public static Optional<Hotel> hotel(Authentication authentication) {

        if (authentication == null) {
            return Optional.empty();
        }

        Object principal = authentication.getPrincipal();

        if (principal instanceof AdminUserDetails adminUserDetails) {
            return Optional.ofNullable(adminUserDetails.getAdmin().getHotel());
        }

        if (principal instanceof BellboyHeadUserDetails bellboyHeadUserDetails) {
            return Optional.ofNullable(bellboyHeadUserDetails.getBellboyHead().getHotel());
        }

        return Optional.empty();
    }
}
