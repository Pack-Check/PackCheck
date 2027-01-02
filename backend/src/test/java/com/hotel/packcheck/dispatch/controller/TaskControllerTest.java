package com.hotel.packcheck.dispatch.controller;

import com.hotel.packcheck.dispatch.dto.TaskRequest;
import com.hotel.packcheck.account.domain.Admin;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.dispatch.domain.TaskType;
import com.hotel.packcheck.dispatch.exception.TaskRejectedException;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.auth.security.AdminUserDetails;
import com.hotel.packcheck.dispatch.service.TaskService;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.CsvSource;
import org.junit.jupiter.params.provider.ValueSource;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.security.authentication.UsernamePasswordAuthenticationToken;
import org.springframework.security.core.Authentication;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.mockito.Mockito.doThrow;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;

@ExtendWith(MockitoExtension.class)
class TaskControllerTest {

    @Mock
    private TaskService taskService;

    private static Authentication adminAuth(long hotelId) {
        Hotel hotel = new Hotel();
        hotel.setHotelId(hotelId);
        hotel.setHotelName("Grand Hotel");

        Admin admin = new Admin();
        admin.setEmail("admin@hotel.test");
        admin.setHotel(hotel);

        AdminUserDetails details = new AdminUserDetails(admin);
        return new UsernamePasswordAuthenticationToken(details, null, details.getAuthorities());
    }

    private static TaskRequest request(String cartId, TaskType taskType) {
        TaskRequest request = new TaskRequest();
        request.setCartId(cartId);
        request.setRequestedFloor(3);
        request.setRequestedRoom("301");
        request.setTaskType(taskType);
        return request;
    }

    @Test
    void returnsOkWhenCartAcknowledgesTask() {
        TaskController controller = new TaskController(taskService);
        Authentication auth = adminAuth(1L);
        TaskRequest req = request("CRT-10", TaskType.CHECK_IN);

        ResponseEntity<String> response = controller.createTask(auth, req);

        assertEquals(HttpStatus.OK, response.getStatusCode());
        assertEquals("Task request sent", response.getBody());
        verify(taskService).sendTaskRequest(req, ((AdminUserDetails) auth.getPrincipal()).getAdmin().getHotel());
    }

    @ParameterizedTest
    @CsvSource({
            "BUSY, 'Cart is currently busy. Please try again shortly.'",
            "MAINTENANCE, 'Cart is under maintenance. Please select another cart.'",
            "NOT_READY, 'Cart is not ready to accept tasks. Please try again shortly.'",
            "NO_ACK, 'Cart did not respond. Please try again.'",
            "UPDATING, 'Cart is updating its firmware. Please try again later.'",
            "OFFLINE, 'Cart is offline. Please select another cart.'",
            "OCCUPIED, 'Cart already has luggage on it. Please select another cart.'",
            "FAULT, 'Cart reports a fault. Please select another cart.'",
            "INTERRUPTED, 'Task request could not be completed. Please try again.'",
            "DUPLICATE_TASK, 'A task request with this ID is already in progress.'"
    })
    void returnsConflictWithSafeMessageForKnownRejectionReason(String reason, String expectedMessage) {
        TaskController controller = new TaskController(taskService);
        Authentication auth = adminAuth(1L);
        Hotel hotel = ((AdminUserDetails) auth.getPrincipal()).getAdmin().getHotel();
        TaskRequest req = request("CRT-10", TaskType.CHECK_IN);

        doThrow(new TaskRejectedException("Internal details must not be exposed.", reason, "t-1"))
                .when(taskService).sendTaskRequest(req, hotel);

        ResponseEntity<String> response = controller.createTask(auth, req);

        assertEquals(HttpStatus.CONFLICT, response.getStatusCode());
        assertEquals(expectedMessage, response.getBody());
    }

    @Test
    void returnsGenericMessageForUnknownRejectionReason() {
        TaskController controller = new TaskController(taskService);
        Authentication auth = adminAuth(1L);
        Hotel hotel = ((AdminUserDetails) auth.getPrincipal()).getAdmin().getHotel();
        TaskRequest req = request("CRT-10", TaskType.CHECK_IN);

        doThrow(new TaskRejectedException("Internal details must not be exposed.", "UNRECOGNIZED", "t-1"))
                .when(taskService).sendTaskRequest(req, hotel);

        ResponseEntity<String> response = controller.createTask(auth, req);

        assertEquals(HttpStatus.CONFLICT, response.getStatusCode());
        assertEquals("Task request was rejected.", response.getBody());
    }

    @Test
    void returnsForbiddenWhenCartDoesNotBelongToHotel() {
        TaskController controller = new TaskController(taskService);
        Authentication auth = adminAuth(1L);
        Hotel hotel = ((AdminUserDetails) auth.getPrincipal()).getAdmin().getHotel();
        TaskRequest req = request("CRT-99", TaskType.CHECK_IN);

        doThrow(new IllegalArgumentException("Cart not found for this hotel."))
                .when(taskService).sendTaskRequest(req, hotel);

        ResponseEntity<String> response = controller.createTask(auth, req);

        assertEquals(HttpStatus.FORBIDDEN, response.getStatusCode());
        assertEquals("Task request is not permitted.", response.getBody());
    }

    @Test
    void returnsBadRequestWhenTaskTypeMissingOrTaskIdTooLong() {
        TaskController controller = new TaskController(taskService);
        Authentication auth = adminAuth(1L);

        ResponseEntity<String> missingType = controller.createTask(auth, request("CRT-10", null));
        assertEquals(HttpStatus.BAD_REQUEST, missingType.getStatusCode());

        TaskRequest longTaskIdReq = request("CRT-10", TaskType.CHECK_IN);
        longTaskIdReq.setTaskId("x".repeat(MqttService.MAX_TASK_ID_LENGTH + 1));
        ResponseEntity<String> oversizedId = controller.createTask(auth, longTaskIdReq);
        assertEquals(HttpStatus.BAD_REQUEST, oversizedId.getStatusCode());

        verifyNoInteractions(taskService);
    }

    @ParameterizedTest
    @ValueSource(strings = {"", "Room 402", "12A", "12045", "-1", "1 2"})
    void returnsBadRequestForARoomTheCartCannotShow(String room) {
        TaskController controller = new TaskController(taskService);
        TaskRequest req = request("CRT-10", TaskType.CHECK_IN);
        req.setRequestedRoom(room);

        ResponseEntity<String> response = controller.createTask(adminAuth(1L), req);

        assertEquals(HttpStatus.BAD_REQUEST, response.getStatusCode());
        assertEquals("Room must be a number with 1 to 4 digits.", response.getBody());
        verifyNoInteractions(taskService);
    }
}
