package com.hotel.packcheck.controller;

import com.hotel.packcheck.dto.BellboyHeadRegistrationRequest;
import com.hotel.packcheck.dto.BellboyHeadRegistrationResponse;
import com.hotel.packcheck.entity.Admin;
import com.hotel.packcheck.entity.BellboyHead;
import com.hotel.packcheck.entity.Hotel;
import com.hotel.packcheck.exception.BellboyHeadAlreadyExistsException;
import com.hotel.packcheck.security.AdminUserDetails;
import com.hotel.packcheck.security.BellboyHeadUserDetails;
import com.hotel.packcheck.service.BellboyHeadAuthenticationService;
import com.hotel.packcheck.service.BellboyHeadService;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.security.authentication.UsernamePasswordAuthenticationToken;
import org.springframework.security.core.Authentication;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;
import static org.mockito.Mockito.when;

@ExtendWith(MockitoExtension.class)
class BellboyHeadControllerTest {

    @Mock
    private BellboyHeadAuthenticationService bellboyHeadAuthenticationService;

    @Mock
    private BellboyHeadService bellboyHeadService;

    @Test
    void rejectsUnauthenticatedRegistration() {
        BellboyHeadController controller = new BellboyHeadController(
                bellboyHeadAuthenticationService,
                bellboyHeadService
        );

        ResponseEntity<BellboyHeadRegistrationResponse> response =
                controller.register(null, new BellboyHeadRegistrationRequest());

        assertEquals(HttpStatus.UNAUTHORIZED, response.getStatusCode());
        verifyNoInteractions(bellboyHeadService);
    }

    @Test
    void rejectsNonAdminPrincipal() {
        BellboyHeadController controller = new BellboyHeadController(
                bellboyHeadAuthenticationService,
                bellboyHeadService
        );
        BellboyHead bellboyHead = new BellboyHead();
        bellboyHead.setLoginId("BBH-ABC123");
        BellboyHeadUserDetails userDetails = new BellboyHeadUserDetails(bellboyHead);
        Authentication auth = new UsernamePasswordAuthenticationToken(
                userDetails,
                null,
                userDetails.getAuthorities()
        );

        ResponseEntity<BellboyHeadRegistrationResponse> response =
                controller.register(auth, new BellboyHeadRegistrationRequest());

        assertEquals(HttpStatus.FORBIDDEN, response.getStatusCode());
        verifyNoInteractions(bellboyHeadService);
    }

    @Test
    void registersForAuthenticatedAdminHotelWithoutRequestBody() {
        BellboyHeadController controller = new BellboyHeadController(
                bellboyHeadAuthenticationService,
                bellboyHeadService
        );
        Authentication auth = adminAuth(1L, "Grand Hotel");
        BellboyHeadRegistrationResponse expected =
                new BellboyHeadRegistrationResponse(10L, "BBH-123456", "SecretPass@12");

        when(bellboyHeadService.register(1L)).thenReturn(expected);

        ResponseEntity<BellboyHeadRegistrationResponse> response =
                controller.register(auth, null);

        assertEquals(HttpStatus.OK, response.getStatusCode());
        assertNotNull(response.getBody());
        assertEquals(10L, response.getBody().getBellboyHeadId());
        assertEquals("BBH-123456", response.getBody().getLoginId());
        assertEquals("SecretPass@12", response.getBody().getPassword());
        verify(bellboyHeadService).register(1L);
    }

    @Test
    void registersWhenClientHotelNameMatchesAuthenticatedAdminHotel() {
        BellboyHeadController controller = new BellboyHeadController(
                bellboyHeadAuthenticationService,
                bellboyHeadService
        );
        Authentication auth = adminAuth(1L, "Grand Hotel");
        BellboyHeadRegistrationRequest request = new BellboyHeadRegistrationRequest();
        request.setHotelName("  grand hotel  ");
        BellboyHeadRegistrationResponse expected =
                new BellboyHeadRegistrationResponse(10L, "BBH-123456", "SecretPass@12");

        when(bellboyHeadService.register(1L)).thenReturn(expected);

        ResponseEntity<BellboyHeadRegistrationResponse> response =
                controller.register(auth, request);

        assertEquals(HttpStatus.OK, response.getStatusCode());
        assertEquals(expected, response.getBody());
        verify(bellboyHeadService).register(1L);
    }

    @Test
    void rejectsAdminAttemptingToRegisterForAnotherHotel() {
        BellboyHeadController controller = new BellboyHeadController(
                bellboyHeadAuthenticationService,
                bellboyHeadService
        );
        Authentication auth = adminAuth(1L, "Grand Hotel");
        BellboyHeadRegistrationRequest request = new BellboyHeadRegistrationRequest();
        request.setHotelName("Other Hotel");

        ResponseEntity<BellboyHeadRegistrationResponse> response =
                controller.register(auth, request);

        assertEquals(HttpStatus.FORBIDDEN, response.getStatusCode());
        verifyNoInteractions(bellboyHeadService);
    }

    @Test
    void returnsConflictWhenHotelAlreadyHasBellboyHead() {
        BellboyHeadController controller = new BellboyHeadController(
                bellboyHeadAuthenticationService,
                bellboyHeadService
        );
        when(bellboyHeadService.register(1L))
                .thenThrow(new BellboyHeadAlreadyExistsException(
                        "Bellboy Head account already exists for this hotel."
                ));

        ResponseEntity<BellboyHeadRegistrationResponse> response =
                controller.register(adminAuth(1L, "Grand Hotel"), null);

        assertEquals(HttpStatus.CONFLICT, response.getStatusCode());
    }

    private static Authentication adminAuth(long hotelId, String hotelName) {
        Hotel hotel = new Hotel();
        hotel.setHotelId(hotelId);
        hotel.setHotelName(hotelName);

        Admin admin = new Admin();
        admin.setEmail("admin@hotel.test");
        admin.setPassword("hashed");
        admin.setHotel(hotel);

        AdminUserDetails details = new AdminUserDetails(admin);
        return new UsernamePasswordAuthenticationToken(details, null, details.getAuthorities());
    }
}
