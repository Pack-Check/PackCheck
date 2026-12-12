package com.hotel.packcheck.service;

import com.hotel.packcheck.dto.TaskRequest;
import com.hotel.packcheck.entity.Cart;
import com.hotel.packcheck.entity.Hotel;
import com.hotel.packcheck.repository.CartRepository;
import com.hotel.packcheck.mqtt.MqttService;
import lombok.RequiredArgsConstructor;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.util.Locale;

@Service
@RequiredArgsConstructor
public class TaskService {

    private final MqttService mqttService;
    private final CartRepository cartRepository;

    @Transactional(readOnly = true)
    public void sendTaskRequest(
            TaskRequest request,
            Hotel hotel) {

        if (hotel == null || hotel.getHotelId() == null || hotel.getHotelId() <= 0) {
            throw new IllegalArgumentException("Hotel not found.");
        }
        if (request == null || request.getCartId() == null || request.getCartId().isBlank()) {
            throw new IllegalArgumentException("Cart ID must not be empty.");
        }

        Long hotelId = hotel.getHotelId();
        String canonicalCartId = request.getCartId().trim().toUpperCase(Locale.ROOT);

        Cart cart = cartRepository
                .findByCanonicalCartIdAndHotelHotelId(
                        canonicalCartId,
                        hotelId
                )
                .orElseThrow(() ->
                        new IllegalArgumentException(
                                "Cart not found for this hotel."
                        ));

        if (cart.getHotel() != null
                && cart.getHotel().getHotelId() != null
                && !hotelId.equals(cart.getHotel().getHotelId())) {
            throw new IllegalArgumentException("Cart not found for this hotel.");
        }

        mqttService.publishTaskRequest(
                hotelId,
                cart.getCartId(),
                request.getRequestedFloor(),
                request.getRequestedRoom(),
                request.getTaskType()
        );
    }
}
