package com.hotel.packcheck.auth.security;

import io.jsonwebtoken.Jwts;
import io.jsonwebtoken.security.Keys;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import javax.crypto.SecretKey;
import java.util.Date;

import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertTrue;

class JwtUtilityTest {

    private static final String TEST_SECRET =
            "PackCheckTestSecretKeyMustBeAtLeast32BytesLong";

    private JwtUtility jwtUtility;

    @BeforeEach
    void setUp() {
        jwtUtility = new JwtUtility(TEST_SECRET, 86400000L);
    }

    @Test
    void isTokenValid_acceptsTokenGeneratedWithConfiguredKey() {
        String token = jwtUtility.generateToken("test-user");

        assertTrue(jwtUtility.isTokenValid(token));
    }

    @Test
    void isTokenValid_rejectsUnsignedToken() {
        String unsignedToken = Jwts.builder()
                .subject("test-user")
                .issuedAt(new Date())
                .expiration(new Date(System.currentTimeMillis() + 60000))
                .compact();

        assertFalse(jwtUtility.isTokenValid(unsignedToken));
    }

    @Test
    void isTokenValid_rejectsTokenWithTamperedSignature() {
        String token = jwtUtility.generateToken("test-user");

        String[] parts = token.split("\\.");
        if (parts.length != 3) {
            throw new AssertionError("Expected a signed compact JWT");
        }

        char replacement = parts[2].charAt(0) == 'A' ? 'B' : 'A';
        String tamperedSignature = replacement + parts[2].substring(1);
        String tamperedToken = parts[0] + "." + parts[1] + "." + tamperedSignature;

        assertFalse(jwtUtility.isTokenValid(tamperedToken));
    }
}
