package com.hotel.packcheck.hotel.service;

import com.hotel.packcheck.account.service.AdminService;
import com.hotel.packcheck.floor.service.FloorService;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.hotel.dto.HotelConfigurationRequest;
import com.hotel.packcheck.hotel.dto.HotelConfigurationResponse;
import com.hotel.packcheck.hotel.dto.HotelDetailsUpdateRequest;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

@Service
public class HotelConfigurationService {

    private final HotelService hotelService;
    private final AdminService adminService;
    private final FloorService floorService;

    public HotelConfigurationService(
            HotelService hotelService,
            AdminService adminService,
            FloorService floorService) {

        this.hotelService = hotelService;
        this.adminService = adminService;
        this.floorService = floorService;
    }

    @Transactional
    public HotelConfigurationResponse configureHotel(
            HotelConfigurationRequest request) {
        if (request.getNumberOfFloors() <= 0) {
            throw new IllegalArgumentException(
                    "Number of floors must be greater than zero."
            );
        }
        if (adminService.emailExists(request.getAdminEmail())) {
            throw new IllegalArgumentException(
                    "An admin with this email already exists."
            );
        }
        Hotel hotel = new Hotel();

        hotel.setHotelName(request.getHotelName());
        hotel.setCountry(request.getCountry());
        hotel.setState(request.getState());
        hotel.setCity(request.getCity());
        hotel.setPostalCode(request.getPostalCode());
        hotel.setNumberOfFloors(request.getNumberOfFloors());
        Hotel savedHotel =
                hotelService.createHotel(hotel);

        adminService.createAdmin(
                request.getAdminName(),
                request.getAdminEmail(),
                request.getAdminPassword(),
                savedHotel
        );

        floorService.createFloors(
                savedHotel,
                request.getNumberOfFloors()
        );

        return new HotelConfigurationResponse(
                savedHotel.getHotelId(),
                savedHotel.getHotelName(),
                savedHotel.getCountry(),
                savedHotel.getState(),
                savedHotel.getCity(),
                savedHotel.getPostalCode()
        );
    }
    @Transactional(readOnly = true)
    public HotelConfigurationResponse getHotelDetails(Long hotelId) {

        Hotel hotel = hotelService.getHotelById(hotelId);

        return new HotelConfigurationResponse(
                hotel.getHotelId(),
                hotel.getHotelName(),
                hotel.getCountry(),
                hotel.getState(),
                hotel.getCity(),
                hotel.getPostalCode()
        );
    }

    @Transactional
    public HotelConfigurationResponse updateHotelDetails(
            Long hotelId,
            HotelDetailsUpdateRequest request) {

        Hotel hotel = hotelService.getHotelById(hotelId);

        hotel.setHotelName(request.getHotelName());
        hotel.setCity(request.getCity());
        hotel.setState(request.getState());
        hotel.setCountry(request.getCountry());
        hotel.setPostalCode(request.getPostalCode());

        Hotel updatedHotel = hotelService.updateHotel(hotel);

        return new HotelConfigurationResponse(
                updatedHotel.getHotelId(),
                updatedHotel.getHotelName(),
                updatedHotel.getCountry(),
                updatedHotel.getState(),
                updatedHotel.getCity(),
                updatedHotel.getPostalCode()
        );
    }
}