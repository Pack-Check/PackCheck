package com.hotel.packcheck.cart.service;

import com.hotel.packcheck.cart.dto.CartCountResponse;
import com.hotel.packcheck.cart.dto.CartResponse;
import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.cart.domain.CartRepository;
import com.hotel.packcheck.cart.event.CartRemoved;
import org.hibernate.exception.ConstraintViolationException;
import org.springframework.context.ApplicationEventPublisher;
import org.springframework.dao.DataIntegrityViolationException;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.util.List;
import java.util.Locale;
import java.util.Optional;
import com.hotel.packcheck.cart.domain.CartMode;
@Service
public class CartService {

    public static final String CART_ALREADY_REGISTERED =
            "This cart ID is already registered.";

    private final CartRepository cartRepository;
    private final MqttService mqttService;
    private final ApplicationEventPublisher eventPublisher;

    public CartService(
            CartRepository cartRepository,
            MqttService mqttService,
            ApplicationEventPublisher eventPublisher) {
        this.cartRepository = cartRepository;
        this.mqttService = mqttService;
        this.eventPublisher = eventPublisher;
    }

    @Transactional
    public CartResponse addCart(String cartId, Hotel hotel) {

        if (hotel == null || hotel.getHotelId() == null || hotel.getHotelId() <= 0) {
            throw new IllegalArgumentException("Hotel must not be null.");
        }

        String normalizedCartId = normalizeAndValidateNewCartId(cartId);
        String canonicalCartId = canonicalizeCartId(normalizedCartId);

        // Cart IDs are unique across all hotels. The message does not say
        // which hotel owns the cart, so no other hotel's data is revealed.
        if (cartRepository.existsByCanonicalCartId(canonicalCartId)) {

            throw new IllegalArgumentException(CART_ALREADY_REGISTERED);
        }

        Cart cart = new Cart();

        cart.setCartId(normalizedCartId);
        cart.setCanonicalCartId(canonicalCartId);
        cart.setHotel(hotel);

        Cart savedCart;
        try {
            savedCart = cartRepository.saveAndFlush(cart);
        } catch (DataIntegrityViolationException exception) {
            for (Throwable cause = exception; cause != null; cause = cause.getCause()) {
                if (cause instanceof ConstraintViolationException constraint
                        && "uk_canonical_cart_id".equalsIgnoreCase(constraint.getConstraintName())) {
                    throw new IllegalArgumentException(
                            CART_ALREADY_REGISTERED,
                            exception
                    );
                }
            }
            throw exception;
        }

        return new CartResponse(
                savedCart.getCartRecordId(),
                savedCart.getCartId(),
                savedCart.getMode()
        );
    }

    @Transactional(readOnly = true)
    public List<CartResponse> getCartsByHotel(Long hotelId) {

        return cartRepository
                .findByHotelHotelId(hotelId)
                .stream()
                .map(cart -> new CartResponse(
                        cart.getCartRecordId(),
                        cart.getCartId(),
                        cart.getMode()
                ))
                .toList();
    }
    @Transactional
    public void removeCart(String cartId, Long hotelId) {
        if (hotelId == null || hotelId <= 0) {
            throw new IllegalArgumentException("Hotel ID must be a positive number.");
        }

        Cart cart = cartRepository
                .findByCanonicalCartIdAndHotelHotelId(
                        canonicalizeCartId(cartId),
                        hotelId
                )
                .orElseThrow(() ->
                        new IllegalArgumentException(
                                "Cart not found for this hotel."
                        ));

        cartRepository.delete(cart);
        eventPublisher.publishEvent(new CartRemoved(hotelId, cart.getCanonicalCartId()));
    }
    @Transactional(readOnly = true)
    public CartCountResponse getCartCounts(Long hotelId) {

        long activeCarts =
                cartRepository.countByHotelHotelIdAndMode(
                        hotelId,
                        CartMode.ACTIVE
                );

        long maintenanceCarts =
                cartRepository.countByHotelHotelIdAndMode(
                        hotelId,
                        CartMode.MAINTENANCE
                );

        return new CartCountResponse(
                activeCarts,
                maintenanceCarts
        );
    }
    @Transactional
    public void updateCartMode(
            String cartId,
            Long hotelId,
            CartMode mode) {
        if (hotelId == null || hotelId <= 0) {
            throw new IllegalArgumentException("Hotel ID must be a positive number.");
        }
        if (mode == null) {
            throw new IllegalArgumentException("Cart mode must not be null.");
        }

        Cart cart = cartRepository
                .findByCanonicalCartIdAndHotelHotelId(
                        canonicalizeCartId(cartId),
                        hotelId
                )
                .orElseThrow(() ->
                        new IllegalArgumentException(
                                "Cart not found for this hotel."
                        ));

        if (cart.getHotel() != null
                && cart.getHotel().getHotelId() != null
                && !hotelId.equals(cart.getHotel().getHotelId())) {
            throw new IllegalArgumentException("Cart not found for this hotel.");
        }

        cart.setMode(mode);

        cartRepository.save(cart);

        mqttService.publishModeUpdate(
                cart.getCartId(),
                mode
        );

    }

    /**
     * Finds a cart only if it belongs to the given hotel.
     * Other modules use this instead of CartRepository.
     */
    @Transactional(readOnly = true)
    public Optional<Cart> findCartInHotel(String cartId, Long hotelId) {
        if (hotelId == null || hotelId <= 0) {
            return Optional.empty();
        }
        return cartRepository.findByCanonicalCartIdAndHotelHotelId(
                canonicalizeCartId(cartId),
                hotelId
        );
    }

    /**
     * Finds a cart by its ID in any hotel (cart IDs are globally unique).
     */
    @Transactional(readOnly = true)
    public Optional<Cart> findCart(String cartId) {
        return cartRepository.findByCanonicalCartId(
                canonicalizeCartId(cartId)
        );
    }

    private String normalizeAndValidateNewCartId(String cartId) {
        if (cartId == null || cartId.isBlank()) {
            throw new IllegalArgumentException("Cart ID must not be empty.");
        }

        String trimmed = cartId.trim();
        if (trimmed.length() > Cart.MAX_CART_ID_LENGTH) {
            throw new IllegalArgumentException(
                    "Cart ID must be at most " + Cart.MAX_CART_ID_LENGTH + " characters."
            );
        }
        for (int i = 0; i < trimmed.length(); i++) {
            char ch = trimmed.charAt(i);
            if (Character.isWhitespace(ch) || Character.isISOControl(ch)
                    || ch == '/' || ch == '+' || ch == '#'
                    || ch == '.' || ch == '$' || ch == '[' || ch == ']') {
                throw new IllegalArgumentException(
                        "Cart ID contains invalid characters."
                );
            }
        }
        return trimmed;
    }

    private String canonicalizeCartId(String cartId) {
        if (cartId == null || cartId.isBlank()) {
            throw new IllegalArgumentException("Cart ID must not be empty.");
        }

        return cartId.trim().toUpperCase(Locale.ROOT);
    }

}