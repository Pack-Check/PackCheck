package com.hotel.packcheck.cart.domain;

import org.springframework.data.jpa.repository.JpaRepository;

import java.util.List;
import java.util.Optional;

public interface CartRepository
        extends JpaRepository<Cart, Long> {

    List<Cart> findByHotelHotelId(Long hotelId);

    Optional<Cart> findByCanonicalCartIdAndHotelHotelId(
            String canonicalCartId,
            Long hotelId
    );

    Optional<Cart> findByCanonicalCartId(String canonicalCartId);

    boolean existsByCanonicalCartId(String canonicalCartId);

    long countByHotelHotelIdAndMode(
            Long hotelId,
            CartMode mode
    );

}