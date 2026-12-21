package com.hotel.packcheck.floor.service;

import com.hotel.packcheck.floor.dto.FloorRequest;
import com.hotel.packcheck.floor.dto.FloorResponse;
import com.hotel.packcheck.floor.domain.Floor;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.floor.domain.FloorRepository;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.util.ArrayList;
import java.util.List;

@Service
public class FloorService {

    private final FloorRepository floorRepository;

    public FloorService(FloorRepository floorRepository) {
        this.floorRepository = floorRepository;
    }

    /**
     * Creates floors 1..numberOfFloors for a newly configured hotel.
     */
    @Transactional
    public void createFloors(
            Hotel hotel,
            int numberOfFloors) {

        if (numberOfFloors <= 0) {
            throw new IllegalArgumentException(
                    "Number of floors must be greater than zero."
            );
        }

        List<Floor> floors = new ArrayList<>(numberOfFloors);

        for (int floorNumber = 1;
             floorNumber <= numberOfFloors;
             floorNumber++) {

            Floor floor = new Floor();
            floor.setFloorNumber(floorNumber);
            floor.setHotel(hotel);
            floors.add(floor);
        }

        floorRepository.saveAll(floors);
    }

    @Transactional
    public FloorResponse addFloor(
            Hotel hotel,
            FloorRequest request) {

        Long hotelId = hotel.getHotelId();

        if (floorRepository
                .findByHotelHotelIdAndFloorNumber(
                        hotelId,
                        request.getFloorNumber()
                )
                .isPresent()) {

            throw new IllegalArgumentException(
                    "Floor number already exists in this hotel."
            );
        }

        Floor floor = new Floor();

        floor.setHotel(hotel);
        floor.setFloorNumber(
                request.getFloorNumber()
        );

        Floor savedFloor =
                floorRepository.save(floor);

        return new FloorResponse(
                savedFloor.getFloorId(),
                savedFloor.getFloorNumber()
        );
    }

    @Transactional
    public void deleteFloor(
            Hotel hotel,
            int floorNumber) {

        Long hotelId = hotel.getHotelId();

        Floor floor = floorRepository
                .findByHotelHotelIdAndFloorNumber(
                        hotelId,
                        floorNumber
                )
                .orElseThrow(() ->
                        new IllegalArgumentException(
                                "Floor not found for this hotel."
                        ));

        floorRepository.delete(floor);
    }
}