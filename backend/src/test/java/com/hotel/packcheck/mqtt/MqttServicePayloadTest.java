package com.hotel.packcheck.mqtt;

import tools.jackson.databind.ObjectMapper;
import com.hotel.packcheck.enums.TaskType;
import org.junit.jupiter.api.Test;

import java.util.ArrayList;
import java.util.List;

import static org.junit.jupiter.api.Assertions.assertEquals;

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

        List<String> keys = new ArrayList<>();
        node.fieldNames().forEachRemaining(keys::add);
        assertEquals(List.of("requestedFloor", "requestedRoom", "taskType"), keys);

        String nullPayload = service.buildTaskRequestPayload(1, null, TaskType.CHECK_OUT);
        var nullNode = parser.readTree(nullPayload);
        assertEquals("null", nullNode.get("requestedRoom").asText());
    }
}
