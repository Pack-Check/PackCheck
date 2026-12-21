package com.hotel.packcheck.telemetry.mqtt;

import com.hotel.packcheck.dispatch.domain.TaskType;
import org.junit.jupiter.api.Test;
import tools.jackson.databind.ObjectMapper;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;

class MqttServicePayloadTest {

    @Test
    void roomValueWithQuotesAndBackslashesProducesValidJson() throws Exception {
        ObjectMapper objectMapper = new ObjectMapper();
        MqttService service = new MqttService(null, null, objectMapper, null, null, null);

        String room = "Room \"101\"\\path";
        String payload = service.buildTaskRequestPayload(3, room, TaskType.CHECK_IN);

        ObjectMapper parser = new ObjectMapper();
        var node = parser.readTree(payload);
        assertEquals(room, node.get("requestedRoom").asText());
        assertEquals(3, node.get("requestedFloor").asInt());
        assertEquals("CHECK_IN", node.get("taskType").asText());

        int floorIndex = payload.indexOf("\"requestedFloor\"");
        int roomIndex = payload.indexOf("\"requestedRoom\"");
        int taskTypeIndex = payload.indexOf("\"taskType\"");
        assertEquals(true, floorIndex < roomIndex && roomIndex < taskTypeIndex);

        String nullPayload = service.buildTaskRequestPayload(1, null, TaskType.CHECK_OUT);
        var nullNode = parser.readTree(nullPayload);
        assertEquals("null", nullNode.get("requestedRoom").asText());
    }

    @Test
    void nullTaskTypeIsRejected() {
        MqttService service = new MqttService(
                null,
                null,
                new ObjectMapper(),
                null,
                null,
                null
        );

        assertThrows(
                IllegalArgumentException.class,
                () -> service.buildTaskRequestPayload(3, "Room 101", null)
        );
    }

    @Test
    void taskIdIsIncludedInPayloadAndBoundedToFirmwareLimit() throws Exception {
        ObjectMapper objectMapper = new ObjectMapper();
        MqttService service = new MqttService(null, null, objectMapper, null, null, null);

        String taskId = "3f2b8c1e-6d4a-4b7e-9a1c-2e5f7d9b0a12";
        String payload = service.buildTaskRequestPayload(4, "Room 402", TaskType.CHECK_OUT, taskId);

        var node = objectMapper.readTree(payload);
        assertEquals(4, node.get("requestedFloor").asInt());
        assertEquals("Room 402", node.get("requestedRoom").asText());
        assertEquals("CHECK_OUT", node.get("taskType").asText());
        assertEquals(taskId, node.get("taskId").asText());

        String overLimitTaskId = "a".repeat(MqttService.MAX_TASK_ID_LENGTH + 1);
        assertThrows(
                IllegalArgumentException.class,
                () -> service.buildTaskRequestPayload(4, "Room 402", TaskType.CHECK_OUT, overLimitTaskId)
        );
    }
}
