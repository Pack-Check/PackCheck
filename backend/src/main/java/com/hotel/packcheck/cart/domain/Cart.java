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
                @UniqueConstraint(
                        name = "uk_cart_hotel",
                        columnNames = {"hotel_id", "canonical_cart_id"}
                )
        }
)
@Getter
@Setter
@NoArgsConstructor
public class Cart {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long cartRecordId;

    @Column(name = "cart_id", nullable = false)
    private String cartId;

    @Column(name = "canonical_cart_id", nullable = false)
    private String canonicalCartId;

    @Enumerated(EnumType.STRING)
    @Column(nullable = false)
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