package com.hotel.packcheck.repository;

import com.google.firebase.FirebaseApp;
import com.hotel.packcheck.dto.AdminLoginRequest;
import com.hotel.packcheck.dto.AdminLoginResponse;
import com.hotel.packcheck.dto.BellboyHeadLoginRequest;
import com.hotel.packcheck.dto.BellboyHeadLoginResponse;
import com.hotel.packcheck.dto.BellboyHeadRegistrationResponse;
import com.hotel.packcheck.dto.CartResponse;
import com.hotel.packcheck.dto.HotelConfigurationRequest;
import com.hotel.packcheck.dto.HotelConfigurationResponse;
import com.hotel.packcheck.entity.BellboyHead;
import com.hotel.packcheck.entity.Hotel;
import com.hotel.packcheck.enums.CartMode;
import com.hotel.packcheck.mqtt.MqttService;
import com.hotel.packcheck.repository.BellboyHeadRepository;
import com.hotel.packcheck.repository.CartRepository;
import com.hotel.packcheck.repository.HotelRepository;
import com.hotel.packcheck.service.AdminAuthenticationService;
import com.hotel.packcheck.service.BellboyHeadAuthenticationService;
import com.hotel.packcheck.service.BellboyHeadService;
import com.hotel.packcheck.service.CartService;
import com.hotel.packcheck.service.FirebaseRealtimeService;
import com.hotel.packcheck.service.HotelConfigurationService;
import org.junit.jupiter.api.Test;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.test.context.bean.override.mockito.MockitoBean;

import java.util.List;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.mockito.Mockito.verify;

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
    void cartsAreScopedAndReusedSafelyAcrossMultipleHotelsInDatabase() {
        Hotel hotelA = saveHotel("Grand Hotel A");
        Hotel hotelB = saveHotel("Royal Hotel B");

        CartResponse cartA = cartService.addCart("CRT-01", hotelA);
        CartResponse cartB = cartService.addCart("CRT-01", hotelB);

        assertEquals("CRT-01", cartA.getCartId());
        assertEquals("CRT-01", cartB.getCartId());

        // Same hotel canonical duplicate still rejected
        assertThrows(IllegalArgumentException.class,
                () -> cartService.addCart(" crt-01 ", hotelA));

        // Listing, counts, mode updates, and removal remain isolated per hotel
        List<CartResponse> aList = cartService.getCartsByHotel(hotelA.getHotelId());
        List<CartResponse> bList = cartService.getCartsByHotel(hotelB.getHotelId());
        assertEquals(1, aList.size());
        assertEquals(1, bList.size());

        cartService.updateCartMode("crt-01", hotelA.getHotelId(), CartMode.MAINTENANCE);
        verify(mqttService).publishModeUpdate(hotelA.getHotelId(), "CRT-01", CartMode.MAINTENANCE);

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
    void databaseEnforcesUniquenessPerHotelAndAllowsReuseAcrossHotels() {
        Hotel hotelA = saveHotel("Constraint Hotel A");
        Hotel hotelB = saveHotel("Constraint Hotel B");

        com.hotel.packcheck.entity.Cart c1 = new com.hotel.packcheck.entity.Cart();
        c1.setCartId("CRT-77");
        c1.setHotel(hotelA);
        cartRepository.saveAndFlush(c1);

        com.hotel.packcheck.entity.Cart c2 = new com.hotel.packcheck.entity.Cart();
        c2.setCartId("CRT-77");
        c2.setHotel(hotelB);
        cartRepository.saveAndFlush(c2);

        com.hotel.packcheck.entity.Cart duplicateInHotelA = new com.hotel.packcheck.entity.Cart();
        duplicateInHotelA.setCartId(" crt-77 ");
        duplicateInHotelA.setHotel(hotelA);
        assertThrows(org.springframework.dao.DataIntegrityViolationException.class,
                () -> cartRepository.saveAndFlush(duplicateInHotelA));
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
