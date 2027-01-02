package com.hotel.packcheck.floor.domain;

import org.springframework.data.jpa.repository.JpaRepository;

import java.util.Optional;

public interface FloorRepository extends JpaRepository<Floor, Long> {

    Optional<Floor> findByHotelHotelIdAndFloorNumber(
            Long hotelId,
            int floorNumber
    );
}
