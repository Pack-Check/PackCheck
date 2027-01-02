package com.hotel.packcheck.telemetry.mqtt;

import com.hotel.packcheck.cart.domain.CartMode;
import com.hotel.packcheck.common.config.MqttConfig;
import com.hotel.packcheck.dispatch.domain.TaskType;
import com.hotel.packcheck.dispatch.exception.TaskRejectedException;
import com.hotel.packcheck.telemetry.event.CartStatusReceived;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.ArgumentCaptor;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;
import tools.jackson.databind.ObjectMapper;

import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

import static org.junit.jupiter.api.Assertions.assertDoesNotThrow;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyBoolean;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.doAnswer;
import static org.mockito.Mockito.doThrow;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;

@ExtendWith(MockitoExtension.class)
class MqttServiceTest {

    private static final String TASK_TOPIC = "packcheck/v1/cart/CRT-10/task";
    private static final String MODE_TOPIC = "packcheck/v1/cart/CRT-10/mode";

    @Mock
    private MqttConnection connection;

    private final ObjectMapper objectMapper = new ObjectMapper();
    private MqttConfig config;
    private MqttService service;

    @BeforeEach
    void setUp() {
        config = new MqttConfig();
        config.setTaskAckTimeoutMs(250L);
        service = new MqttService(config, connection, objectMapper);
    }

    @Test
    void modeIsRetained() throws Exception {
        service.publishModeUpdate("CRT-10", CartMode.MAINTENANCE);
        verify(connection).publish(MODE_TOPIC, "{\"mode\":\"MAINTENANCE\"}", true);

        service.republishMode("CRT-10", CartMode.ACTIVE);
        verify(connection).publishAsync(MODE_TOPIC, "{\"mode\":\"ACTIVE\"}", true);
    }

    @Test
    void taskIsNeverRetainedAndCarriesItsId() throws Exception {
        answerTaskWith(status("task-1", "WAITING_FOR_ACCEPT", null));

        service.dispatchTaskRequest("CRT-10", 3, "301", TaskType.CHECK_IN, "task-1");

        ArgumentCaptor<String> payload = ArgumentCaptor.forClass(String.class);
        verify(connection).publish(eq(TASK_TOPIC), payload.capture(), eq(false));
        var node = objectMapper.readTree(payload.getValue());
        assertEquals(3, node.get("requestedFloor").asInt());
        assertEquals("301", node.get("requestedRoom").asString());
        assertEquals("CHECK_IN", node.get("taskType").asString());
        assertEquals("task-1", node.get("taskId").asString());
    }

    @Test
    void refusalOfThisTaskIsReported() throws Exception {
        answerTaskWith(
                status("other-task", "IN_PROGRESS", null),     // not about this task
                status("task-2", "IN_PROGRESS", "BUSY")
        );

        TaskRejectedException exception = assertThrows(TaskRejectedException.class,
                () -> service.dispatchTaskRequest("CRT-10", 2, "204", TaskType.CHECK_IN, "task-2"));

        assertEquals("BUSY", exception.getReason());
        assertEquals("task-2", exception.getTaskId());
    }

    @Test
    void noAnswerIsReported() {
        config.setTaskAckTimeoutMs(40L);

        TaskRejectedException exception = assertThrows(TaskRejectedException.class,
                () -> service.dispatchTaskRequest("CRT-10", 2, "204", TaskType.CHECK_IN, "task-3"));

        assertEquals("NO_ACK", exception.getReason());
    }

    @Test
    void sameTaskIdCannotBeSentTwiceAtOnce() throws Exception {
        config.setTaskAckTimeoutMs(10_000L);
        CountDownLatch published = new CountDownLatch(1);
        doAnswer(invocation -> {
            published.countDown();
            return null;
        }).when(connection).publish(eq(TASK_TOPIC), anyString(), anyBoolean());

        CompletableFuture<Void> first = CompletableFuture.runAsync(() ->
                service.dispatchTaskRequest("CRT-10", 2, "204", TaskType.CHECK_IN, "task-4"));
        assertTrue(published.await(5, TimeUnit.SECONDS));

        TaskRejectedException exception = assertThrows(TaskRejectedException.class,
                () -> service.dispatchTaskRequest("crt-10", 3, "301", TaskType.CHECK_IN, "task-4"));
        assertEquals("DUPLICATE_TASK", exception.getReason());

        service.onCartStatus(status("task-4", "WAITING_FOR_ACCEPT", null));
        first.get(5, TimeUnit.SECONDS);
        verify(connection, times(1)).publish(anyString(), anyString(), anyBoolean());
    }

    @Test
    void publishFailureIsReportedAndTheTaskIdCanBeUsedAgain() throws Exception {
        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .when(connection).publish(anyString(), anyString(), anyBoolean());

        for (int attempt = 0; attempt < 2; attempt++) {
            assertThrows(IllegalStateException.class,
                    () -> service.dispatchTaskRequest("CRT-10", 2, "204", TaskType.CHECK_IN, "task-5"));
        }
    }

    @Test
    void statusWithoutAWaitingTaskIsIgnored() {
        assertDoesNotThrow(() -> service.onCartStatus(status(null, "IDLE", null)));
        assertDoesNotThrow(() -> service.onCartStatus(status("unknown", "IDLE", "BUSY")));
    }

    @Test
    void invalidInputIsRejectedBeforePublishing() {
        String tooLong = "a".repeat(MqttService.MAX_TASK_ID_LENGTH + 1);
        assertThrows(IllegalArgumentException.class,
                () -> service.dispatchTaskRequest("CRT-10", 1, "101", TaskType.CHECK_IN, tooLong));
        assertThrows(IllegalArgumentException.class,
                () -> service.dispatchTaskRequest("CRT-10", 1, "101", TaskType.CHECK_IN, " "));
        assertThrows(IllegalArgumentException.class,
                () -> service.dispatchTaskRequest("CRT-10", 1, "101", null, "task-6"));
        assertThrows(IllegalArgumentException.class,
                () -> service.dispatchTaskRequest("CRT/10", 1, "101", TaskType.CHECK_IN, "task-6"));
        assertThrows(IllegalArgumentException.class,
                () -> service.publishModeUpdate("CRT-10", null));

        verifyNoInteractions(connection);
    }

    @Test
    void roomWithQuotesAndBackslashesStaysValidJson() {
        String room = "Room \"101\"\\path";
        String payload = service.buildTaskRequestPayload(3, room, TaskType.CHECK_OUT, "task-7");

        assertEquals(room, objectMapper.readTree(payload).get("requestedRoom").asString());
    }

    private void answerTaskWith(CartStatusReceived... answers) throws Exception {
        doAnswer(invocation -> {
            for (CartStatusReceived answer : answers) {
                service.onCartStatus(answer);
            }
            return null;
        }).when(connection).publish(eq(TASK_TOPIC), any(), anyBoolean());
    }

    private static CartStatusReceived status(String taskId, String taskStatus, String refused) {
        return new CartStatusReceived(1L, "CRT-10", taskId, taskStatus, refused, 0L);
    }
}
