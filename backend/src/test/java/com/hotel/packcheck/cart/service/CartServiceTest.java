package com.hotel.packcheck.cart.service;

import com.hotel.packcheck.cart.dto.CartResponse;
import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.cart.domain.CartRepository;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import java.util.Optional;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;

@ExtendWith(MockitoExtension.class)
class CartServiceTest {

    @Mock
    private CartRepository cartRepository;

    @Mock
    private MqttService mqttService;

    @Test
    void allowsSameCartIdAcrossDifferentHotels() {
        CartService service = new CartService(cartRepository, mqttService);
        Hotel hotel1 = hotel(1L, "Hotel One");
        Hotel hotel2 = hotel(2L, "Hotel Two");

        when(cartRepository.existsByCanonicalCartIdAndHotelHotelId("CRT-10", 1L))
                .thenReturn(false);
        when(cartRepository.existsByCanonicalCartIdAndHotelHotelId("CRT-10", 2L))
                .thenReturn(false);
        when(cartRepository.saveAndFlush(any(Cart.class)))
                .thenAnswer(invocation -> invocation.getArgument(0));

        CartResponse r1 = service.addCart("CRT-10", hotel1);
        CartResponse r2 = service.addCart("CRT-10", hotel2);

        assertEquals("CRT-10", r1.getCartId());
        assertEquals("CRT-10", r2.getCartId());
        verify(cartRepository).existsByCanonicalCartIdAndHotelHotelId("CRT-10", 1L);
        verify(cartRepository).existsByCanonicalCartIdAndHotelHotelId("CRT-10", 2L);
    }

    @Test
    void rejectsDuplicateCanonicalCartIdWithinSameHotel() {
        CartService service = new CartService(cartRepository, mqttService);
        Hotel hotel1 = hotel(1L, "Hotel One");

        when(cartRepository.existsByCanonicalCartIdAndHotelHotelId("CRT-10", 1L))
                .thenReturn(true);

        IllegalArgumentException ex = assertThrows(
                IllegalArgumentException.class,
                () -> service.addCart(" crt-10 ", hotel1)
        );
        assertEquals("Cart is already registered with this hotel.", ex.getMessage());
    }

    @Test
    void rejectsInvalidCartCharactersOnAdd() {
        CartService service = new CartService(cartRepository, mqttService);
        Hotel hotel1 = hotel(1L, "Hotel One");

        assertThrows(IllegalArgumentException.class, () -> service.addCart("CRT/10", hotel1));
        assertThrows(IllegalArgumentException.class, () -> service.addCart("CRT+10", hotel1));
        assertThrows(IllegalArgumentException.class, () -> service.addCart("CRT#10", hotel1));
        assertThrows(IllegalArgumentException.class, () -> service.addCart("   ", hotel1));
    }

    @Test
    void removesCartUsingCanonicalIdAndHotel() {
        CartService service = new CartService(cartRepository, mqttService);
        Cart cart = cart("CRT-10", 42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        service.removeCart(" crt-10 ", 42L);

        verify(cartRepository).delete(cart);
    }

    @Test
    void rejectsRemovingCartBelongingToAnotherHotel() {
        CartService service = new CartService(cartRepository, mqttService);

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
        CartService service = new CartService(cartRepository, mqttService);
        Cart cart = cart("CRT-10", 42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        service.updateCartMode("crt-10", 42L, CartMode.MAINTENANCE);

        verify(cartRepository).save(cart);
        verify(mqttService).publishModeUpdate(42L, "CRT-10", CartMode.MAINTENANCE);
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
