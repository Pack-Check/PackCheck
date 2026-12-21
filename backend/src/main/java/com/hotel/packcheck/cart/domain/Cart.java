package com.hotel.packcheck.cart.domain;

import jakarta.persistence.*;
import lombok.Getter;
import lombok.NoArgsConstructor;
import lombok.Setter;

import java.util.Locale;
import com.hotel.packcheck.hotel.domain.Hotel;

@Entity
@Table(
        name = "carts",
        uniqueConstraints = {
                // A cart ID belongs to exactly one hotel (carts never move between hotels).
                @UniqueConstraint(
                        name = "uk_canonical_cart_id",
                        columnNames = "canonical_cart_id"
                )
        },
        indexes = {
                @Index(name = "idx_carts_hotel_id", columnList = "hotel_id")
        }
)
@Getter
@Setter
@NoArgsConstructor
public class Cart {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long cartRecordId;

    public static final int MAX_CART_ID_LENGTH = 64;

    @Column(name = "cart_id", nullable = false, length = MAX_CART_ID_LENGTH)
    private String cartId;

    @Column(name = "canonical_cart_id", nullable = false, length = MAX_CART_ID_LENGTH)
    private String canonicalCartId;

    @Enumerated(EnumType.STRING)
    @Column(nullable = false, length = 16)
    private CartMode mode = CartMode.ACTIVE;

    @ManyToOne(fetch = FetchType.LAZY, optional = false)
    @JoinColumn(name = "hotel_id", nullable = false)
    private Hotel hotel;

    @PrePersist
    @PreUpdate
    public void normalizeCartId() {
        canonicalCartId = cartId == null
                ? null
                : cartId.trim().toUpperCase(Locale.ROOT);
    }
}