package com.hotel.packcheck.cart.service;

import com.hotel.packcheck.cart.dto.CartResponse;
import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.cart.event.CartRemoved;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.cart.domain.CartRepository;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;
import org.springframework.context.ApplicationEventPublisher;

import java.util.Optional;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;
import static org.mockito.Mockito.when;

@ExtendWith(MockitoExtension.class)
class CartServiceTest {

    @Mock
    private CartRepository cartRepository;

    @Mock
    private MqttService mqttService;

    @Mock
    private ApplicationEventPublisher events;

    @Test
    void addsNewCartUsingGlobalCartIdCheck() {
        CartService service = new CartService(cartRepository, mqttService, events);
        Hotel hotel1 = hotel(1L, "Hotel One");

        when(cartRepository.existsByCanonicalCartId("CRT-10"))
                .thenReturn(false);
        when(cartRepository.saveAndFlush(any(Cart.class)))
                .thenAnswer(invocation -> invocation.getArgument(0));

        CartResponse response = service.addCart(" crt-10 ", hotel1);

        assertEquals("crt-10", response.getCartId());
        verify(cartRepository).existsByCanonicalCartId("CRT-10");
    }

    @Test
    void rejectsCartIdAlreadyRegisteredInAnyHotel() {
        CartService service = new CartService(cartRepository, mqttService, events);
        Hotel hotel2 = hotel(2L, "Hotel Two");

        // CRT-10 already belongs to some hotel (same or another)
        when(cartRepository.existsByCanonicalCartId("CRT-10"))
                .thenReturn(true);

        IllegalArgumentException ex = assertThrows(
                IllegalArgumentException.class,
                () -> service.addCart(" crt-10 ", hotel2)
        );
        assertEquals(CartService.CART_ALREADY_REGISTERED, ex.getMessage());
        verify(cartRepository, never()).saveAndFlush(any(Cart.class));
    }

    @Test
    void rejectsCartIdLongerThan64Characters() {
        CartService service = new CartService(cartRepository, mqttService, events);
        Hotel hotel1 = hotel(1L, "Hotel One");

        assertThrows(
                IllegalArgumentException.class,
                () -> service.addCart("C".repeat(65), hotel1)
        );
    }

    @Test
    void findCartInHotelReturnsEmptyForInvalidHotelId() {
        CartService service = new CartService(cartRepository, mqttService, events);

        assertTrue(service.findCartInHotel("CRT-10", null).isEmpty());
        assertTrue(service.findCartInHotel("CRT-10", 0L).isEmpty());
        verifyNoInteractions(cartRepository);
    }

    @Test
    void rejectsInvalidCartCharactersOnAdd() {
        CartService service = new CartService(cartRepository, mqttService, events);
        Hotel hotel1 = hotel(1L, "Hotel One");

        assertThrows(IllegalArgumentException.class, () -> service.addCart("CRT/10", hotel1));
        assertThrows(IllegalArgumentException.class, () -> service.addCart("CRT+10", hotel1));
        assertThrows(IllegalArgumentException.class, () -> service.addCart("CRT#10", hotel1));
        assertThrows(IllegalArgumentException.class, () -> service.addCart("   ", hotel1));
    }

    @Test
    void removesCartUsingCanonicalIdAndHotel() {
        CartService service = new CartService(cartRepository, mqttService, events);
        Cart cart = cart("CRT-10", 42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        service.removeCart(" crt-10 ", 42L);

        verify(cartRepository).delete(cart);
        verify(events).publishEvent(new CartRemoved(42L, "CRT-10"));
    }

    @Test
    void rejectsRemovingCartBelongingToAnotherHotel() {
        CartService service = new CartService(cartRepository, mqttService, events);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 99L))
                .thenReturn(Optional.empty());

        IllegalArgumentException ex = assertThrows(
                IllegalArgumentException.class,
                () -> service.removeCart("CRT-10", 99L)
        );
        assertEquals("Cart not found for this hotel.", ex.getMessage());
    }

    @Test
    void updatesCartModeAndPublishesUsingHotelAndStoredCartId() {
        CartService service = new CartService(cartRepository, mqttService, events);
        Cart cart = cart("CRT-10", 42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        service.updateCartMode("crt-10", 42L, CartMode.MAINTENANCE);

        verify(cartRepository).save(cart);
        verify(mqttService).publishModeUpdate("CRT-10", CartMode.MAINTENANCE);
    }

    private static Hotel hotel(long id, String name) {
        Hotel hotel = new Hotel();
        hotel.setHotelId(id);
        hotel.setHotelName(name);
        return hotel;
    }

    private static Cart cart(String cartId, long hotelId) {
        Cart cart = new Cart();
        cart.setCartId(cartId);
        cart.setCanonicalCartId(cartId);
        cart.setHotel(hotel(hotelId, "Hotel " + hotelId));
        return cart;
    }
}
