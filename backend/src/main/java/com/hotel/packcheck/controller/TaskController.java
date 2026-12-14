package com.hotel.packcheck.controller;

import com.hotel.packcheck.dto.TaskRequest;
import com.hotel.packcheck.entity.Hotel;
import com.hotel.packcheck.security.AdminUserDetails;
import com.hotel.packcheck.security.BellboyHeadUserDetails;
import com.hotel.packcheck.exception.TaskRejectedException;
import com.hotel.packcheck.mqtt.MqttService;
import com.hotel.packcheck.service.TaskService;
import lombok.RequiredArgsConstructor;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.security.core.Authentication;
import org.springframework.web.bind.annotation.*;

@RestController
@RequestMapping("/packcheck")
@RequiredArgsConstructor
public class TaskController {

    private final TaskService taskService;

    @PostMapping("/request")
    public ResponseEntity<String> createTask(
            Authentication authentication,
            @RequestBody TaskRequest request) {

        Hotel hotel;

        if (authentication.getPrincipal()
                instanceof AdminUserDetails adminUserDetails) {

            hotel = adminUserDetails
                    .getAdmin()
                    .getHotel();

        } else if (authentication.getPrincipal()
                instanceof BellboyHeadUserDetails bellboyHeadUserDetails) {

            hotel = bellboyHeadUserDetails
                    .getBellboyHead()
                    .getHotel();

        } else {

            return ResponseEntity
                    .status(HttpStatus.FORBIDDEN)
                    .body("Access denied.");
        }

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
            case "INTERRUPTED" -> "Task request could not be completed. Please try again.";
            case "DUPLICATE_TASK" -> "A task request with this ID is already in progress.";
            default -> "Task request was rejected.";
        };
    }
}
