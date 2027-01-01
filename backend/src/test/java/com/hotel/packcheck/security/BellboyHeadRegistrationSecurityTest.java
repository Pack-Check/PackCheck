package com.hotel.packcheck.security;

import com.hotel.packcheck.controller.BellboyHeadController;
import com.hotel.packcheck.dto.BellboyHeadRegistrationResponse;
import com.hotel.packcheck.entity.Admin;
import com.hotel.packcheck.entity.BellboyHead;
import com.hotel.packcheck.entity.Hotel;
import com.hotel.packcheck.exception.BellboyHeadAlreadyExistsException;
import com.hotel.packcheck.service.BellboyHeadAuthenticationService;
import com.hotel.packcheck.service.BellboyHeadService;
import org.junit.jupiter.api.Test;
import org.springframework.beans.factory.annotation.Autowired;
import org.springframework.boot.test.context.TestConfiguration;
import org.springframework.boot.webmvc.test.autoconfigure.WebMvcTest;
import org.springframework.boot.web.servlet.FilterRegistrationBean;
import org.springframework.context.annotation.Bean;
import org.springframework.context.annotation.Import;
import org.springframework.http.MediaType;
import org.springframework.security.config.annotation.web.configuration.EnableWebSecurity;
import org.springframework.security.core.userdetails.UsernameNotFoundException;
import org.springframework.security.oauth2.client.registration.ClientRegistrationRepository;
import org.springframework.test.context.bean.override.mockito.MockitoBean;
import org.springframework.test.web.servlet.MockMvc;

import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;
import static org.mockito.Mockito.when;
import static org.springframework.test.web.servlet.request.MockMvcRequestBuilders.post;
import static org.springframework.test.web.servlet.result.MockMvcResultMatchers.jsonPath;
import static org.springframework.test.web.servlet.result.MockMvcResultMatchers.status;

@WebMvcTest(BellboyHeadController.class)
@Import({
        SecurityConfig.class,
        JwtAuthFilter.class,
        PasswordConfig.class,
        BellboyHeadRegistrationSecurityTest.TestBeans.class
})
class BellboyHeadRegistrationSecurityTest {

    private static final String TEST_SECRET =
            "PackCheckTestSecretKeyMustBeAtLeast32BytesLong";

    @Autowired
    private MockMvc mockMvc;

    @Autowired
    private JwtUtility jwtUtility;

    @MockitoBean
    private BellboyHeadService bellboyHeadService;

    @MockitoBean
    private BellboyHeadAuthenticationService bellboyHeadAuthenticationService;

    @MockitoBean(name = "adminUserDetailsService")
    private AdminUserDetailsService adminUserDetailsService;

    @MockitoBean(name = "bellboyHeadUserDetailsService")
    private BellboyHeadUserDetailsService bellboyHeadUserDetailsService;

    @MockitoBean
    private GoogleOAuth2SuccessHandler googleOAuth2SuccessHandler;

    @TestConfiguration
    @EnableWebSecurity
    static class TestBeans {
        @Bean
        JwtUtility jwtUtility() {
            return new JwtUtility(TEST_SECRET, 3600000L);
        }

        @Bean
        FilterRegistrationBean<JwtAuthFilter> jwtAuthFilterRegistration(JwtAuthFilter filter) {
            FilterRegistrationBean<JwtAuthFilter> registration = new FilterRegistrationBean<>(filter);
            registration.setEnabled(false);
            return registration;
        }

        @Bean
        ClientRegistrationRepository clientRegistrationRepository() {
            return mock(ClientRegistrationRepository.class);
        }
    }

    @Test
    void anonymousRegistrationIsRejectedWithUnauthorized() throws Exception {
        mockMvc.perform(post("/bellboy-head/register")
                        .contentType(MediaType.APPLICATION_JSON)
                        .content("{\"hotelName\":\"Grand Hotel\"}"))
                .andExpect(status().isUnauthorized());

        verifyNoInteractions(bellboyHeadService);
    }

    @Test
    void nonAdminBellboyHeadCannotRegisterAnotherBellboyHead() throws Exception {
        BellboyHead bellboyHead = new BellboyHead();
        bellboyHead.setLoginId("BBH-USER01");
        bellboyHead.setPassword("hashed");
        bellboyHead.setHotel(hotel(1L, "Grand Hotel"));

        when(adminUserDetailsService.loadUserByUsername("BBH-USER01"))
                .thenThrow(new UsernameNotFoundException("Not an admin"));
        when(bellboyHeadUserDetailsService.loadUserByUsername("BBH-USER01"))
                .thenReturn(new BellboyHeadUserDetails(bellboyHead));

        String token = jwtUtility.generateToken("BBH-USER01");

        mockMvc.perform(post("/bellboy-head/register")
                        .header("Authorization", "Bearer " + token)
                        .contentType(MediaType.APPLICATION_JSON)
                        .content("{\"hotelName\":\"Grand Hotel\"}"))
                .andExpect(status().isForbidden());

        verifyNoInteractions(bellboyHeadService);
    }

    @Test
    void authorizedAdminCanRegisterBellboyHeadForOwnHotel() throws Exception {
        Admin admin = admin("admin@grand.test", hotel(1L, "Grand Hotel"));
        when(adminUserDetailsService.loadUserByUsername("admin@grand.test"))
                .thenReturn(new AdminUserDetails(admin));
        when(bellboyHeadService.register(1L))
                .thenReturn(new BellboyHeadRegistrationResponse(7L, "BBH-NEW001", "TempPass@42"));

        String token = jwtUtility.generateToken("admin@grand.test");

        mockMvc.perform(post("/bellboy-head/register")
                        .header("Authorization", "Bearer " + token)
                        .contentType(MediaType.APPLICATION_JSON)
                        .content("{\"hotelName\":\"Grand Hotel\"}"))
                .andExpect(status().isOk())
                .andExpect(jsonPath("$.bellboyHeadId").value(7))
                .andExpect(jsonPath("$.loginId").value("BBH-NEW001"))
                .andExpect(jsonPath("$.password").value("TempPass@42"));

        verify(adminUserDetailsService).loadUserByUsername("admin@grand.test");
        verify(bellboyHeadService).register(1L);
    }

    @Test
    void adminCannotRegisterBellboyHeadForAnotherHotel() throws Exception {
        Admin admin = admin("admin@grand.test", hotel(1L, "Grand Hotel"));
        when(adminUserDetailsService.loadUserByUsername("admin@grand.test"))
                .thenReturn(new AdminUserDetails(admin));

        String token = jwtUtility.generateToken("admin@grand.test");

        mockMvc.perform(post("/bellboy-head/register")
                        .header("Authorization", "Bearer " + token)
                        .contentType(MediaType.APPLICATION_JSON)
                        .content("{\"hotelName\":\"Rival Hotel\"}"))
                .andExpect(status().isForbidden());

        verifyNoInteractions(bellboyHeadService);
    }

    @Test
    void duplicateRegistrationReturnsConflict() throws Exception {
        Admin admin = admin("admin@grand.test", hotel(1L, "Grand Hotel"));
        when(adminUserDetailsService.loadUserByUsername("admin@grand.test"))
                .thenReturn(new AdminUserDetails(admin));
        when(bellboyHeadService.register(1L))
                .thenThrow(new BellboyHeadAlreadyExistsException(
                        "Bellboy Head account already exists for this hotel."
                ));

        String token = jwtUtility.generateToken("admin@grand.test");

        mockMvc.perform(post("/bellboy-head/register")
                        .header("Authorization", "Bearer " + token)
                        .contentType(MediaType.APPLICATION_JSON))
                .andExpect(status().isConflict());
    }

    private static Hotel hotel(Long id, String name) {
        Hotel hotel = new Hotel();
        hotel.setHotelId(id);
        hotel.setHotelName(name);
        return hotel;
    }

    private static Admin admin(String email, Hotel hotel) {
        Admin admin = new Admin();
        admin.setEmail(email);
        admin.setPassword("hashed");
        admin.setHotel(hotel);
        return admin;
    }
}
