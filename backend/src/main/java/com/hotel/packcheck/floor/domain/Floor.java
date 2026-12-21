package com.hotel.packcheck.floor.domain;

import jakarta.persistence.*;
import lombok.Getter;
import lombok.NoArgsConstructor;
import lombok.Setter;
import com.hotel.packcheck.hotel.domain.Hotel;

@Entity
@Table(
        name = "floors",
        uniqueConstraints = {
                @UniqueConstraint(
                        name = "uk_floor_hotel",
                        columnNames = {"hotel_id", "floor_number"}
                )
        }
)
@Getter
@Setter
@NoArgsConstructor
public class Floor {

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long floorId;

    @Column(name = "floor_number", nullable = false)
    private int floorNumber;
    @Column(name = "bssid_1")
    private String bssid1;

    @Column(name = "bssid_2")
    private String bssid2;

    @Column(name = "bssid_3")
    private String bssid3;

    @Column(name = "bssid_4")
    private String bssid4;

    @Column(name = "bssid_5")
    private String bssid5;

    @Column(name = "bssid_6")
    private String bssid6;

    @Column(name = "bssid_7")
    private String bssid7;

    @Column(name = "bssid_8")
    private String bssid8;

    @Column(name = "bssid_9")
    private String bssid9;

    @Column(name = "bssid_10")
    private String bssid10;

    @Column(name = "bssid_11")
    private String bssid11;

    @Column(name = "bssid_12")
    private String bssid12;

    @Column(name = "bssid_13")
    private String bssid13;

    @Column(name = "bssid_14")
    private String bssid14;

    @Column(name = "bssid_15")
    private String bssid15;

    @Column(name = "bssid_16")
    private String bssid16;

    @Column(name = "bssid_17")
    private String bssid17;

    @Column(name = "bssid_18")
    private String bssid18;

    @Column(name = "bssid_19")
    private String bssid19;

    @Column(name = "bssid_20")
    private String bssid20;
    @ManyToOne(fetch = FetchType.LAZY, optional = false)
    @JoinColumn(name = "hotel_id", nullable = false)
    private Hotel hotel;
}