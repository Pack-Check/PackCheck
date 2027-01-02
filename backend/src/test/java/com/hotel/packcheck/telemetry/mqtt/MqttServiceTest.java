package com.hotel.packcheck.telemetry.mqtt;

import com.hotel.packcheck.cart.domain.CartMode;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.ArgumentCaptor;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;
import tools.jackson.databind.ObjectMapper;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.mockito.ArgumentMatchers.anyBoolean;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.doThrow;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;

@ExtendWith(MockitoExtension.class)
class MqttServiceTest {

    private static final String TASK_TOPIC = "packcheck/v1/cart/CRT-10/task";
    private static final String MODE_TOPIC = "packcheck/v1/cart/CRT-10/mode";

    @Mock
    private MqttConnection connection;

    private final ObjectMapper objectMapper = new ObjectMapper();
    private MqttService service;

    @BeforeEach
    void setUp() {
        service = new MqttService(connection, objectMapper);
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
        service.publishTask("CRT-10", 3, "301", "CHECK_IN", "task-1");

        ArgumentCaptor<String> payload = ArgumentCaptor.forClass(String.class);
        verify(connection).publish(eq(TASK_TOPIC), payload.capture(), eq(false));
        var node = objectMapper.readTree(payload.getValue());
        assertEquals(3, node.get("requestedFloor").asInt());
        assertEquals("301", node.get("requestedRoom").asString());
        assertEquals("CHECK_IN", node.get("taskType").asString());
        assertEquals("task-1", node.get("taskId").asString());
    }

    @Test
    void cancelIsNeverRetainedAndDoesNotWait() {
        service.publishCancel("CRT-10", "task-1");

        verify(connection).publishAsync(
                TASK_TOPIC, "{\"action\":\"cancel\",\"taskId\":\"task-1\"}", false);
    }

    @Test
    void publishFailureIsReported() throws Exception {
        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .when(connection).publish(anyString(), anyString(), anyBoolean());

        assertThrows(IllegalStateException.class,
                () -> service.publishTask("CRT-10", 2, "204", "CHECK_IN", "task-5"));
    }

    @Test
    void invalidInputIsRejectedBeforePublishing() {
        String tooLong = "a".repeat(MqttService.MAX_TASK_ID_LENGTH + 1);
        assertThrows(IllegalArgumentException.class,
                () -> service.publishTask("CRT-10", 1, "101", "CHECK_IN", tooLong));
        assertThrows(IllegalArgumentException.class,
                () -> service.publishTask("CRT-10", 1, "101", "CHECK_IN", " "));
        assertThrows(IllegalArgumentException.class,
                () -> service.publishTask("CRT-10", 1, "101", null, "task-6"));
        assertThrows(IllegalArgumentException.class,
                () -> service.publishTask("CRT/10", 1, "101", "CHECK_IN", "task-6"));
        assertThrows(IllegalArgumentException.class,
                () -> service.publishModeUpdate("CRT-10", null));

        verifyNoInteractions(connection);
    }

    @Test
    void roomWithQuotesAndBackslashesStaysValidJson() {
        String room = "Room \"101\"\\path";
        String payload = service.buildTaskRequestPayload(3, room, "CHECK_OUT", "task-7");

        assertEquals(room, objectMapper.readTree(payload).get("requestedRoom").asString());
    }
}
