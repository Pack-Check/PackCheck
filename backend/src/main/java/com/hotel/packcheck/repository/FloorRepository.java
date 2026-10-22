package com.hotel.packcheck.repository;

import com.hotel.packcheck.entity.Floor;
import org.springframework.data.jpa.repository.JpaRepository;

import java.util.List;
import java.util.Optional;

public interface FloorRepository extends JpaRepository<Floor, Long> {

    List<Floor> findByHotelHotelId(Long hotelId);

    Optional<Floor> findByFloorNumberAndHotelHotelId(
            int floorNumber,
            Long hotelId
    );

    boolean existsByFloorNumberAndHotelHotelId(
            int floorNumber,
            Long hotelId
    );

    Optional<Floor> findByHotelHotelIdAndBssid1(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid2(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid3(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid4(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid5(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid6(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid7(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid8(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid9(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid10(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid11(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid12(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid13(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid14(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid15(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid16(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid17(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid18(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid19(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndBssid20(
            Long hotelId,
            String bssid
    );

    Optional<Floor> findByHotelHotelIdAndFloorNumber(
            Long hotelId,
            int floorNumber
    );

}