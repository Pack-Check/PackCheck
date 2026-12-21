package com.hotel.packcheck.dispatch.service;

import com.hotel.packcheck.dispatch.dto.TaskRequest;
import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.dispatch.domain.TaskType;
import com.hotel.packcheck.dispatch.exception.TaskRejectedException;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.cart.domain.CartRepository;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.ArgumentCaptor;
import org.mockito.ArgumentMatchers;
import org.mockito.InOrder;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import java.util.Optional;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertFalse;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.Mockito.doThrow;
import static org.mockito.Mockito.inOrder;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;
import static org.mockito.Mockito.when;

/**
 * Validates that TaskService enforces cart ownership per hotel and prevents
 * dispatching carts that are not registered to the requesting hotel.
 */
@ExtendWith(MockitoExtension.class)
class TaskServiceTest {

    @Mock
    private CartRepository cartRepository;

    @Mock
    private MqttService mqttService;

    private TaskService taskService() {
        return new TaskService(mqttService, cartRepository);
    }

    private static Hotel hotel(long id) {
        Hotel hotel = new Hotel();
        hotel.setHotelId(id);
        hotel.setHotelName("Test Hotel");
        return hotel;
    }

    private static Cart cart(String cartId, long hotelId) {
        Cart cart = new Cart();
        cart.setCartId(cartId);
        Hotel hotel = hotel(hotelId);
        cart.setHotel(hotel);
        return cart;
    }

    private static TaskRequest request(String cartId, int floor, String room, TaskType taskType) {
        TaskRequest request = new TaskRequest();
        request.setCartId(cartId);
        request.setRequestedFloor(floor);
        request.setRequestedRoom(room);
        request.setTaskType(taskType);
        return request;
    }

    @Test
    void dispatchesWhenCartBelongsToHotel() {
        TaskService service = taskService();
        Hotel hotel = hotel(42L);
        Cart cart = cart("CRT-10", 42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        TaskRequest req = request("CRT-10", 3, "Room 301", TaskType.CHECK_IN);

        service.sendTaskRequest(req, hotel);

        verify(cartRepository).findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L);
        ArgumentCaptor<String> taskIdCaptor = ArgumentCaptor.forClass(String.class);
        InOrder inOrder = inOrder(mqttService, cartRepository);
        inOrder.verify(mqttService).dispatchTaskRequest(
                ArgumentMatchers.eq(42L),
                ArgumentMatchers.eq("CRT-10"),
                ArgumentMatchers.eq(3),
                ArgumentMatchers.eq("Room 301"),
                ArgumentMatchers.eq(TaskType.CHECK_IN),
                taskIdCaptor.capture()
        );
        String generatedTaskId = taskIdCaptor.getValue();
        assertNotNull(generatedTaskId);
        assertFalse(generatedTaskId.isBlank());
        assertTrue(generatedTaskId.length() <= MqttService.MAX_TASK_ID_LENGTH);
    }

    @Test
    void dispatchesUsingCanonicalCartIdAndPreservesRegisteredCartId() {
        TaskService service = taskService();
        Hotel hotel = hotel(42L);
        Cart cart = cart("CRT-10", 42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        TaskRequest req = request(" crt-10 ", 3, "Room 301", TaskType.CHECK_IN);
        req.setTaskId("custom-task-42");

        service.sendTaskRequest(req, hotel);

        verify(cartRepository).findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L);
        verify(mqttService).dispatchTaskRequest(
                42L,
                "CRT-10",
                3,
                "Room 301",
                TaskType.CHECK_IN,
                "custom-task-42"
        );
    }

    @Test
    void rejectsMaintenanceCartBeforePublishingToMqtt() {
        TaskService service = taskService();
        Hotel hotel = hotel(42L);
        Cart cart = cart("CRT-10", 42L);
        cart.setMode(CartMode.MAINTENANCE);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        TaskRequest req = request("CRT-10", 3, "Room 301", TaskType.CHECK_IN);

        TaskRejectedException ex = assertThrows(
                TaskRejectedException.class,
                () -> service.sendTaskRequest(req, hotel)
        );

        assertEquals("MAINTENANCE", ex.getReason());
        assertTrue(ex.getMessage().contains("maintenance mode"));
        verifyNoInteractions(mqttService);
    }

    @Test
    void dispatchesWhenCartReturnsFromMaintenanceToActiveMode() {
        TaskService service = taskService();
        Hotel hotel = hotel(42L);
        Cart cart = cart("CRT-10", 42L);
        cart.setMode(CartMode.MAINTENANCE);
        cart.setMode(CartMode.ACTIVE);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        TaskRequest req = request("CRT-10", 3, "Room 301", TaskType.CHECK_IN);
        req.setTaskId("task-active-again");

        service.sendTaskRequest(req, hotel);

        verify(mqttService).dispatchTaskRequest(
                42L,
                "CRT-10",
                3,
                "Room 301",
                TaskType.CHECK_IN,
                "task-active-again"
        );
    }

    @Test
    void propagatesTaskRejectedExceptionWhenBusyCartRefusesAssignment() {
        TaskService service = taskService();
        Hotel hotel = hotel(42L);
        Cart cart = cart("CRT-10", 42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));
        doThrow(new TaskRejectedException("Cart CRT-10 rejected the task because it is busy.", "BUSY", "task-1"))
                .when(mqttService).dispatchTaskRequest(
                        ArgumentMatchers.eq(42L),
                        ArgumentMatchers.eq("CRT-10"),
                        ArgumentMatchers.eq(3),
                        ArgumentMatchers.eq("Room 301"),
                        ArgumentMatchers.eq(TaskType.CHECK_IN),
                        ArgumentMatchers.anyString()
                );

        TaskRequest req = request("CRT-10", 3, "Room 301", TaskType.CHECK_IN);

        TaskRejectedException ex = assertThrows(
                TaskRejectedException.class,
                () -> service.sendTaskRequest(req, hotel)
        );
        assertEquals("BUSY", ex.getReason());
    }

    @Test
    void rejectsCartNotBelongingToHotel() {
        TaskService service = taskService();
        Hotel hotel = hotel(42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-99", 42L))
                .thenReturn(Optional.empty());

        TaskRequest req = request("CRT-99", 3, "Room 301", TaskType.CHECK_IN);

        IllegalArgumentException ex = assertThrows(
                IllegalArgumentException.class,
                () -> service.sendTaskRequest(req, hotel)
        );

        assertEquals("Cart not found for this hotel.", ex.getMessage());
        verify(mqttService, never()).dispatchTaskRequest(
                ArgumentMatchers.anyLong(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.anyInt(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.any(),
                ArgumentMatchers.anyString());
    }

    @Test
    void rejectsHardCodedPlaceholderCart() {
        TaskService service = taskService();
        Hotel hotel = hotel(42L);

        // Hard-coded placeholder CRT-01 must never be accepted for a hotel
        // that has not registered it.
        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-01", 42L))
                .thenReturn(Optional.empty());

        TaskRequest req = request("CRT-01", 1, "Room 101", TaskType.CHECK_IN);

        IllegalArgumentException ex = assertThrows(
                IllegalArgumentException.class,
                () -> service.sendTaskRequest(req, hotel)
        );

        assertEquals("Cart not found for this hotel.", ex.getMessage());
        verify(mqttService, never()).dispatchTaskRequest(
                ArgumentMatchers.anyLong(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.anyInt(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.any(),
                ArgumentMatchers.anyString());
    }

    @Test
    void rejectsCartNotRegisteredToRequestingHotel() {
        TaskService service = taskService();
        Hotel requestingHotel = hotel(1L);
        Hotel registeredHotel = hotel(2L);
        Cart cartRegisteredToAnotherHotel = cart("CRT-10", registeredHotel.getHotelId());

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", requestingHotel.getHotelId()))
                .thenReturn(Optional.empty());

        TaskRequest req = request("CRT-10", 3, "Room 301", TaskType.CHECK_IN);

        IllegalArgumentException ex = assertThrows(
                IllegalArgumentException.class,
                () -> service.sendTaskRequest(req, requestingHotel)
        );

        assertEquals("Cart not found for this hotel.", ex.getMessage());
        verify(cartRepository).findByCanonicalCartIdAndHotelHotelId("CRT-10", requestingHotel.getHotelId());
        verify(mqttService, times(0)).dispatchTaskRequest(
                ArgumentMatchers.anyLong(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.anyInt(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.any(),
                ArgumentMatchers.anyString());
        assertEquals(registeredHotel.getHotelId(), cartRegisteredToAnotherHotel.getHotel().getHotelId());
    }
}
