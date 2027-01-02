package com.hotel.packcheck.telemetry.mqtt;

import org.junit.jupiter.api.Test;
import org.junit.jupiter.params.ParameterizedTest;
import org.junit.jupiter.params.provider.ValueSource;

import java.util.List;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;

class CartTopicTest {

    @Test
    void subscribesOnlyToWhatCartsSend() {
        assertEquals(
                List.of(
                        "packcheck/v1/cart/+/status",
                        "packcheck/v1/cart/+/online",
                        "packcheck/v1/cart/+/ota/state"
                ),
                CartTopic.subscriptions()
        );
    }

    @Test
    void buildsAndParsesTheSameTopic() {
        for (CartTopic.Channel channel : CartTopic.Channel.values()) {
            CartTopic topic = new CartTopic("CRT012026", channel);
            assertEquals(topic, CartTopic.parse(topic.name()));
        }
        assertEquals(
                "packcheck/v1/cart/CRT012026/ota/state",
                new CartTopic("CRT012026", CartTopic.Channel.OTA_STATE).name()
        );
    }

    @ParameterizedTest
    @ValueSource(strings = {
            "",
            "packcheck/v1/cart",
            "packcheck/v1/cart/CRT-10",
            "packcheck/v1/cart//status",
            "packcheck/v1/cart/+/status",
            "packcheck/v1/cart/#/status",
            "packcheck/v1/cart/CRT 10/status",
            "packcheck/v1/cart/CRT-10/status/",
            "packcheck/v1/cart/CRT-10/floor",
            "packcheck/v1/cart/CRT-10/ota",
            "packcheck/v1/hotel/1/cart/CRT-10/status"
    })
    void rejectsOtherTopics(String topic) {
        assertThrows(IllegalArgumentException.class, () -> CartTopic.parse(topic));
    }

    @Test
    void rejectsCartIdsThatWouldChangeTheTopic() {
        for (String cartId : new String[]{null, " ", "CRT/10", "CRT+10", "CRT#10"}) {
            assertThrows(IllegalArgumentException.class,
                    () -> new CartTopic(cartId, CartTopic.Channel.TASK));
        }
    }
}
