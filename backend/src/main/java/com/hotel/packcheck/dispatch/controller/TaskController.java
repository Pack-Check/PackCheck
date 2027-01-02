package com.hotel.packcheck.dispatch.controller;

import com.hotel.packcheck.dispatch.dto.TaskRequest;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.dispatch.exception.TaskRejectedException;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.dispatch.service.TaskService;
import lombok.RequiredArgsConstructor;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.security.core.Authentication;
import org.springframework.web.bind.annotation.*;
import com.hotel.packcheck.auth.security.CurrentUser;
import java.util.Optional;

@RestController
@RequestMapping("/packcheck")
@RequiredArgsConstructor
public class TaskController {

    private final TaskService taskService;

    @PostMapping("/request")
    public ResponseEntity<String> createTask(
            Authentication authentication,
            @RequestBody TaskRequest request) {

        Optional<Hotel> currentHotel = CurrentUser.hotel(authentication);

        if (currentHotel.isEmpty()) {

            return ResponseEntity
                    .status(HttpStatus.FORBIDDEN)
                    .body("Access denied.");
        }

        Hotel hotel = currentHotel.get();

        if (request.getTaskType() == null) {
            return ResponseEntity
                    .badRequest()
                    .body("taskType must not be null");
        }

        if (request.getTaskId() != null
                && request.getTaskId().trim().length() > MqttService.MAX_TASK_ID_LENGTH) {
            return ResponseEntity
                    .badRequest()
                    .body("taskId must be at most " + MqttService.MAX_TASK_ID_LENGTH + " characters");
        }

        if (!TaskService.isValidRoom(request.getRequestedRoom())) {
            return ResponseEntity
                    .badRequest()
                    .body("Room must be a number with 1 to 4 digits.");
        }

        try {

            taskService.sendTaskRequest(
                    request,
                    hotel
            );

            return ResponseEntity.ok(
                    "Task request sent"
            );

        } catch (TaskRejectedException exception) {

            return ResponseEntity
                    .status(HttpStatus.CONFLICT)
                    .body(safeRejectionMessage(exception.getReason()));

        } catch (IllegalArgumentException exception) {

            return ResponseEntity
                    .status(HttpStatus.FORBIDDEN)
                    .body("Task request is not permitted.");
        }
    }

    private static String safeRejectionMessage(String reason) {
        if (reason == null) {
            return "Task request was rejected.";
        }

        return switch (reason) {
            case "BUSY" -> "Cart is currently busy. Please try again shortly.";
            case "MAINTENANCE" -> "Cart is under maintenance. Please select another cart.";
            case "NOT_READY" -> "Cart is not ready to accept tasks. Please try again shortly.";
            case "NO_ACK" -> "Cart did not respond. Please try again.";
            case "UPDATING" -> "Cart is updating its firmware. Please try again later.";
            case "OFFLINE" -> "Cart is offline. Please select another cart.";
            case "OCCUPIED" -> "Cart already has luggage on it. Please select another cart.";
            case "FAULT" -> "Cart reports a fault. Please select another cart.";
            case "INTERRUPTED" -> "Task request could not be completed. Please try again.";
            case "DUPLICATE_TASK" -> "A task request with this ID is already in progress.";
            default -> "Task request was rejected.";
        };
    }
}
