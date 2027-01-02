package com.hotel.packcheck.cart;

import com.google.firebase.FirebaseApp;
import com.hotel.packcheck.account.domain.BellboyHead;
import com.hotel.packcheck.account.domain.BellboyHeadRepository;
import com.hotel.packcheck.auth.dto.AdminLoginRequest;
import com.hotel.packcheck.auth.dto.AdminLoginResponse;
import com.hotel.packcheck.auth.dto.BellboyHeadLoginRequest;
import com.hotel.packcheck.auth.dto.BellboyHeadLoginResponse;
import com.hotel.packcheck.account.dto.BellboyHeadRegistrationResponse;
import com.hotel.packcheck.cart.dto.CartResponse;
import com.hotel.packcheck.hotel.dto.HotelConfigurationRequest;
import com.hotel.packcheck.hotel.dto.HotelConfigurationResponse;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.telemetry.mqtt.MqttConnection;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.auth.service.AdminAuthenticationService;
import com.hotel.packcheck.auth.service.BellboyHeadAuthenticationService;
import com.hotel.packcheck.account.service.BellboyHeadService;
import com.hotel.packcheck.cart.service.CartService;
import com.hotel.packcheck.telemetry.firebase.FirebaseRealtimeService;
import com.hotel.packcheck.hotel.service.HotelConfigurationService;
import org.junit.jupiter.api.Test;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.test.context.bean.override.mockito.MockitoBean;

import java.util.List;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.Mockito.verify;
import com.hotel.packcheck.cart.domain.CartRepository;
import com.hotel.packcheck.hotel.domain.HotelRepository;

@SpringBootTest(properties = {
        "DB_URL=jdbc:h2:mem:cart_hotel_scope;DB_CLOSE_DELAY=-1",
        "DB_USERNAME=sa",
        "DB_PASSWORD=",
        "spring.datasource.driver-class-name=org.h2.Driver",
        "spring.jpa.hibernate.ddl-auto=create-drop",
        "spring.flyway.enabled=false",
        "GOOGLE_CLIENT_ID=test-client-id",
        "GOOGLE_CLIENT_SECRET=test-client-secret",
        "FIREBASE_DATABASE_URL=https://test.firebaseio.com",
        "FIREBASE_CREDENTIALS_PATH=test-service-account.json",
        "MQTT_BROKER=localhost",
        "MQTT_USERNAME=packcheck-backend-test",
        "MQTT_PASSWORD=dedicated-test-password",
        "JWT_SECRET=PackCheckTestSecretKeyMustBeAtLeast32BytesLong",
        "JWT_EXPIRATION=86400000"
})
class CartHotelScopingIntegrationTest {

    @MockitoBean
    FirebaseApp firebaseApp;

    @MockitoBean
    FirebaseRealtimeService firebaseRealtimeService;

    @MockitoBean
    MqttService mqttService;

    @MockitoBean
    MqttConnection mqttConnection;

    @Autowired
    private HotelRepository hotelRepository;

    @Autowired
    private CartService cartService;

    @Autowired
    private HotelConfigurationService hotelConfigurationService;

    @Autowired
    private AdminAuthenticationService adminAuthenticationService;

    @Autowired
    private BellboyHeadService bellboyHeadService;

    @Autowired
    private BellboyHeadRepository bellboyHeadRepository;

    @Autowired
    private BellboyHeadAuthenticationService bellboyHeadAuthenticationService;

    @Test
    void cartBelongsToOneHotelAndStaysIsolated() {
        Hotel hotelA = saveHotel("Grand Hotel A");
        Hotel hotelB = saveHotel("Royal Hotel B");

        CartResponse cartA = cartService.addCart("CRT-01", hotelA);
        CartResponse cartB = cartService.addCart("CRT-02", hotelB);

        assertEquals("CRT-01", cartA.getCartId());
        assertEquals("CRT-02", cartB.getCartId());

        // A cart registered to hotel A cannot be added to hotel B (or again to A)
        IllegalArgumentException otherHotel = assertThrows(IllegalArgumentException.class,
                () -> cartService.addCart(" crt-01 ", hotelB));
        assertEquals(CartService.CART_ALREADY_REGISTERED, otherHotel.getMessage());
        assertThrows(IllegalArgumentException.class,
                () -> cartService.addCart("CRT-01", hotelA));

        // Hotel B cannot change or remove hotel A's cart
        assertThrows(IllegalArgumentException.class,
                () -> cartService.updateCartMode("CRT-01", hotelB.getHotelId(), CartMode.MAINTENANCE));
        assertThrows(IllegalArgumentException.class,
                () -> cartService.removeCart("CRT-01", hotelB.getHotelId()));
        assertTrue(cartService.findCartInHotel("CRT-01", hotelB.getHotelId()).isEmpty());

        // Listing, counts, mode updates, and removal remain isolated per hotel
        List<CartResponse> aList = cartService.getCartsByHotel(hotelA.getHotelId());
        List<CartResponse> bList = cartService.getCartsByHotel(hotelB.getHotelId());
        assertEquals(1, aList.size());
        assertEquals(1, bList.size());

        cartService.updateCartMode("crt-01", hotelA.getHotelId(), CartMode.MAINTENANCE);
        verify(mqttService).publishModeUpdate("CRT-01", CartMode.MAINTENANCE);

        assertEquals(1L, cartService.getCartCounts(hotelA.getHotelId()).getMaintenanceCarts());
        assertEquals(1L, cartService.getCartCounts(hotelB.getHotelId()).getActiveCarts());

        cartService.removeCart("CRT-01", hotelA.getHotelId());
        assertEquals(0, cartService.getCartsByHotel(hotelA.getHotelId()).size());
        assertEquals(1, cartService.getCartsByHotel(hotelB.getHotelId()).size());
    }

    @Test
    void loginResponsesAndHotelDetailsIncludeHotelIdForRtdbNamespacing() {
        HotelConfigurationRequest configRequest = new HotelConfigurationRequest();
        configRequest.setAdminName("Alice Admin");
        configRequest.setAdminEmail("alice@namespace.test");
        configRequest.setAdminPassword("SecretPass123");
        configRequest.setHotelName("Namespace Palace");
        configRequest.setCountry("India");
        configRequest.setState("Karnataka");
        configRequest.setCity("Bengaluru");
        configRequest.setPostalCode("560001");
        configRequest.setNumberOfFloors(4);

        HotelConfigurationResponse configured = hotelConfigurationService.configureHotel(configRequest);

        AdminLoginRequest adminLogin = new AdminLoginRequest();
        adminLogin.setEmail("alice@namespace.test");
        adminLogin.setPassword("SecretPass123");
        AdminLoginResponse adminResp = adminAuthenticationService.login(adminLogin);
        assertEquals(configured.getHotelId(), adminResp.getHotelId());

        BellboyHeadRegistrationResponse bbhReg =
                bellboyHeadService.register(configured.getHotelId());

        BellboyHeadLoginRequest bbhLogin = new BellboyHeadLoginRequest();
        bbhLogin.setLoginId(bbhReg.getLoginId());
        bbhLogin.setPassword(bbhReg.getPassword());
        BellboyHeadLoginResponse bbhResp = bellboyHeadAuthenticationService.login(bbhLogin);
        assertEquals(configured.getHotelId(), bbhResp.getHotelId());

        assertEquals(configured.getHotelId(),
                hotelConfigurationService.getHotelDetails(configured.getHotelId()).getHotelId());
    }

    @Autowired
    private CartRepository cartRepository;

    @Test
    void databaseRejectsSameCartIdInAnotherHotel() {
        Hotel hotelA = saveHotel("Constraint Hotel A");
        Hotel hotelB = saveHotel("Constraint Hotel B");

        com.hotel.packcheck.cart.domain.Cart c1 = new com.hotel.packcheck.cart.domain.Cart();
        c1.setCartId("CRT-77");
        c1.setHotel(hotelA);
        cartRepository.saveAndFlush(c1);

        // Bypasses CartService on purpose: the database itself must refuse it
        com.hotel.packcheck.cart.domain.Cart sameIdOtherHotel = new com.hotel.packcheck.cart.domain.Cart();
        sameIdOtherHotel.setCartId(" crt-77 ");
        sameIdOtherHotel.setHotel(hotelB);
        assertThrows(org.springframework.dao.DataIntegrityViolationException.class,
                () -> cartRepository.saveAndFlush(sameIdOtherHotel));
    }

    @Test
    void databaseEnforcesOneBellboyHeadPerHotel() {
        Hotel hotel = saveHotel("Single Bellboy Head Hotel");

        BellboyHead first = new BellboyHead();
        first.setLoginId("BBH-FIRST1");
        first.setPassword("hashed");
        first.setHotel(hotel);
        bellboyHeadRepository.saveAndFlush(first);

        BellboyHead duplicate = new BellboyHead();
        duplicate.setLoginId("BBH-SECOND1");
        duplicate.setPassword("hashed");
        duplicate.setHotel(hotel);

        assertThrows(org.springframework.dao.DataIntegrityViolationException.class,
                () -> bellboyHeadRepository.saveAndFlush(duplicate));
    }

    private Hotel saveHotel(String name) {
        Hotel hotel = new Hotel();
        hotel.setHotelName(name);
        hotel.setCountry("India");
        hotel.setState("Karnataka");
        hotel.setCity("Bengaluru");
        hotel.setPostalCode("560001");
        hotel.setNumberOfFloors(5);
        return hotelRepository.save(hotel);
    }
}
