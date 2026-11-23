package com.hotel.packcheck.mqtt;

import com.fasterxml.jackson.databind.ObjectMapper;
import com.hotel.packcheck.enums.TaskType;
import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertTrue;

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
    }
}
</text>