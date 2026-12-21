package com.hotel.packcheck.dispatch.service;

import com.hotel.packcheck.dispatch.dto.TaskRequest;
import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.dispatch.exception.TaskRejectedException;
import com.hotel.packcheck.cart.domain.CartRepository;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import lombok.RequiredArgsConstructor;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.util.Locale;
import java.util.UUID;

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

        if (cart.getMode() == CartMode.MAINTENANCE) {
            throw new TaskRejectedException(
                    "Cart " + cart.getCartId() + " is in maintenance mode.",
                    "MAINTENANCE",
                    null
            );
        }

        String taskId = resolveTaskId(request.getTaskId());

        mqttService.dispatchTaskRequest(
                hotelId,
                cart.getCartId(),
                request.getRequestedFloor(),
                request.getRequestedRoom(),
                request.getTaskType(),
                taskId
        );
    }

    private static String resolveTaskId(String rawTaskId) {
        if (rawTaskId == null || rawTaskId.isBlank()) {
            return UUID.randomUUID().toString();
        }
        String trimmed = rawTaskId.trim();
        if (trimmed.length() > MqttService.MAX_TASK_ID_LENGTH) {
            throw new IllegalArgumentException(
                    "taskId must be at most " + MqttService.MAX_TASK_ID_LENGTH + " characters"
            );
        }
        return trimmed;
    }
}
