package com.hotel.packcheck.repository;

import com.hotel.packcheck.entity.Cart;
import com.hotel.packcheck.enums.CartMode;
import org.springframework.data.jpa.repository.JpaRepository;

import java.util.List;
import java.util.Optional;

public interface CartRepository
        extends JpaRepository<Cart, Long> {

    List<Cart> findByHotelHotelId(Long hotelId);

    Optional<Cart> findByCartIdAndHotelHotelId(
            String cartId,
            Long hotelId
    );

    Optional<Cart> findByCanonicalCartIdAndHotelHotelId(
            String canonicalCartId,
            Long hotelId
    );

    boolean existsByCanonicalCartIdAndHotelHotelId(
            String canonicalCartId,
            Long hotelId
    );

    /**
     * Used only when explicit legacy MQTT topic compatibility is enabled and no hotelId
     * is present in the topic, so callers can reject ambiguous multi-hotel matches.
     */
    List<Cart> findAllByCanonicalCartId(String canonicalCartId);

    long countByHotelHotelIdAndMode(
            Long hotelId,
            CartMode mode
    );
    List<Cart> findAllByHotelHotelId(Long hotelId);

}