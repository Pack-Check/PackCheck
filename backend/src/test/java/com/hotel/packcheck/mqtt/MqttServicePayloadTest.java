package com.hotel.packcheck.mqtt;

import com.hotel.packcheck.enums.TaskType;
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
}
