package com.hotel.packcheck.dispatch.service;

import com.hotel.packcheck.cart.domain.Cart;
import com.hotel.packcheck.cart.service.CartService;
import com.hotel.packcheck.common.config.MqttConfig;
import com.hotel.packcheck.dispatch.domain.CartRequest;
import com.hotel.packcheck.dispatch.domain.FailureReason;
import com.hotel.packcheck.dispatch.domain.RequestStatus;
import com.hotel.packcheck.dispatch.domain.TaskType;
import com.hotel.packcheck.dispatch.dto.TaskRequest;
import com.hotel.packcheck.dispatch.exception.TaskRejectedException;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.ArgumentCaptor;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import java.util.Optional;

import static org.junit.jupiter.api.Assertions.assertDoesNotThrow;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyInt;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.doAnswer;
import static org.mockito.Mockito.lenient;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;
import static org.mockito.Mockito.when;

/** Input checks and the details the flow test does not reach. */
@ExtendWith(MockitoExtension.class)
class TaskServiceTest {

    @Mock
    private CartService cartService;
    @Mock
    private CartRequestStore store;
    @Mock
    private CartRequestWatchdog watchdog;
    @Mock
    private MqttService mqttService;

    private final CartAnswers answers = new CartAnswers();
    private TaskService service;
    private Hotel hotel;

    @BeforeEach
    void setUp() {
        MqttConfig config = new MqttConfig();
        config.setTaskAckTimeoutMs(50L);
        service = new TaskService(
                cartService, new CartStateStore(), store, watchdog, answers, mqttService, config);

        hotel = new Hotel();
        hotel.setHotelId(42L);
        Cart cart = new Cart();
        cart.setCartId("Crt-10");
        cart.setCanonicalCartId("CRT-10");
        cart.setHotel(hotel);
        lenient().when(cartService.findCartInHotel("crt-10", 42L)).thenReturn(Optional.of(cart));
        lenient().when(store.save(any())).thenAnswer(invocation -> invocation.getArgument(0));
    }

    @Test
    void createsATaskIdAndUsesTheRegisteredCartId() {
        doAnswer(invocation -> {
            answers.received("CRT-10", invocation.getArgument(4), null);
            return null;
        }).when(mqttService).publishTask(anyString(), anyInt(), anyString(), anyString(), anyString());

        service.sendTaskRequest(request(" 215 "), hotel);

        ArgumentCaptor<String> taskId = ArgumentCaptor.forClass(String.class);
        verify(mqttService).publishTask(eq("Crt-10"), eq(3), eq("215"), eq("CHECK_IN"), taskId.capture());
        assertTrue(!taskId.getValue().isBlank()
                && taskId.getValue().length() <= MqttService.MAX_TASK_ID_LENGTH);
        verify(watchdog).requestStarted();
    }

    @Test
    void answerInTheLastMomentCounts() {
        // The wait is over, but the cart's answer was saved a moment earlier
        when(store.failIfStill(any(), eq(RequestStatus.SENT), eq(FailureReason.NO_ANSWER), any()))
                .thenReturn(false);

        assertDoesNotThrow(() -> service.sendTaskRequest(request("215"), hotel));
        verify(mqttService, never()).publishCancel(anyString(), anyString());
    }

    @Test
    void taskIdCannotBeUsedTwice() {
        when(store.isTaskIdUsed(42L, "T-1")).thenReturn(true);
        TaskRequest request = request("215");
        request.setTaskId(" T-1 ");

        TaskRejectedException exception = assertThrows(TaskRejectedException.class,
                () -> service.sendTaskRequest(request, hotel));

        assertEquals("DUPLICATE_TASK", exception.getReason());
        verify(store, never()).save(any(CartRequest.class));
        verifyNoInteractions(mqttService);
    }

    @Test
    void invalidInputIsNeitherSavedNorSent() {
        TaskRequest otherCart = request("215");
        otherCart.setCartId("CRT-99");
        TaskRequest noType = request("215");
        noType.setTaskType(null);
        TaskRequest longId = request("215");
        longId.setTaskId("x".repeat(MqttService.MAX_TASK_ID_LENGTH + 1));

        for (TaskRequest invalid : new TaskRequest[]{
                null, otherCart, noType, longId, request(null), request("12045")}) {
            assertThrows(IllegalArgumentException.class, () -> service.sendTaskRequest(invalid, hotel));
        }
        assertThrows(IllegalArgumentException.class, () -> service.sendTaskRequest(request("215"), null));

        verify(store, never()).save(any(CartRequest.class));
        verifyNoInteractions(mqttService);
    }

    private static TaskRequest request(String room) {
        TaskRequest request = new TaskRequest();
        request.setCartId("crt-10");
        request.setRequestedFloor(3);
        request.setRequestedRoom(room);
        request.setTaskType(TaskType.CHECK_IN);
        return request;
    }
}
