package com.hotel.packcheck.service;

import com.hotel.packcheck.entity.Cart;
import com.hotel.packcheck.enums.CartMode;
import com.hotel.packcheck.mqtt.MqttService;
import com.hotel.packcheck.repository.CartRepository;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import java.util.Optional;

import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.when;

@ExtendWith(MockitoExtension.class)
class CartServiceTest {

    @Mock
    private CartRepository cartRepository;

    @Mock
    private MqttService mqttService;

    @Test
    void removesCartUsingCanonicalIdAndHotel() {
        CartService service = new CartService(cartRepository, mqttService);
        Cart cart = cart("CRT-10");

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        service.removeCart(" crt-10 ", 42L);

        verify(cartRepository).delete(cart);
    }

    @Test
    void updatesCartModeAndPublishesUsingStoredCartId() {
        CartService service = new CartService(cartRepository, mqttService);
        Cart cart = cart("CRT-10");

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        service.updateCartMode("crt-10", 42L, CartMode.MAINTENANCE);

        verify(cartRepository).save(cart);
        verify(mqttService).publishModeUpdate("CRT-10", CartMode.MAINTENANCE);
    }

    private static Cart cart(String cartId) {
        Cart cart = new Cart();
        cart.setCartId(cartId);
        cart.setCanonicalCartId(cartId);
        return cart;
    }
}
