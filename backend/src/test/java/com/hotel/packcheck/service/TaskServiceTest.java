package com.hotel.packcheck.service;

import com.hotel.packcheck.dto.TaskRequest;
import com.hotel.packcheck.entity.Cart;
import com.hotel.packcheck.entity.Hotel;
import com.hotel.packcheck.enums.TaskType;
import com.hotel.packcheck.mqtt.MqttService;
import com.hotel.packcheck.repository.CartRepository;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.ArgumentMatchers;
import org.mockito.InOrder;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import java.util.Optional;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.mockito.Mockito.inOrder;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;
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
        InOrder inOrder = inOrder(mqttService, cartRepository);
        inOrder.verify(mqttService).publishTaskRequest(42L, "CRT-10", 3, "Room 301", TaskType.CHECK_IN);
    }

    @Test
    void dispatchesUsingCanonicalCartIdAndPreservesRegisteredCartId() {
        TaskService service = taskService();
        Hotel hotel = hotel(42L);
        Cart cart = cart("CRT-10", 42L);

        when(cartRepository.findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L))
                .thenReturn(Optional.of(cart));

        TaskRequest req = request(" crt-10 ", 3, "Room 301", TaskType.CHECK_IN);

        service.sendTaskRequest(req, hotel);

        verify(cartRepository).findByCanonicalCartIdAndHotelHotelId("CRT-10", 42L);
        verify(mqttService).publishTaskRequest(
                42L,
                "CRT-10",
                3,
                "Room 301",
                TaskType.CHECK_IN
        );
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
        verify(mqttService, never()).publishTaskRequest(
                ArgumentMatchers.anyLong(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.anyInt(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.any());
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
        verify(mqttService, never()).publishTaskRequest(
                ArgumentMatchers.anyLong(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.anyInt(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.any());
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
        verify(mqttService, times(0)).publishTaskRequest(
                ArgumentMatchers.anyLong(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.anyInt(),
                ArgumentMatchers.anyString(),
                ArgumentMatchers.any());
        assertEquals(registeredHotel.getHotelId(), cartRegisteredToAnotherHotel.getHotel().getHotelId());
    }
}
