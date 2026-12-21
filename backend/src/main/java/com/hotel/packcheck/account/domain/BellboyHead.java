package com.hotel.packcheck.account.domain;

import jakarta.persistence.*;
import lombok.Getter;
import lombok.NoArgsConstructor;
import lombok.Setter;
import com.hotel.packcheck.hotel.domain.Hotel;

@Entity
@Table(
        name = "bellboy_heads",
        uniqueConstraints = {
                // One bell desk account per hotel.
                @UniqueConstraint(
                        name = "uk_bellboy_head_hotel",
                        columnNames = "hotel_id"
                )
        }
)
@Getter
@Setter
@NoArgsConstructor
public class BellboyHead {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long bellboyHeadId;

    @Column(nullable = false, unique = true)
    private String loginId;

    @Column(nullable = false)
    private String password;

    @ManyToOne(fetch = FetchType.LAZY, optional = false)
    @JoinColumn(name = "hotel_id", nullable = false)
    private Hotel hotel;
}