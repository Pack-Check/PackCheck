package com.hotel.packcheck.mqtt;

import com.hotel.packcheck.config.MqttConfig;
import org.eclipse.paho.mqttv5.client.MqttClient;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import java.lang.reflect.Field;

import static org.mockito.ArgumentMatchers.anyInt;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;

class MqttServiceSubscriptionTest {

    private static final String STATUS_TOPIC = "packcheck/v1/cart/+/status";
    private static final String TASK_TOPIC = "packcheck/v1/cart/+/task";
    private static final String FLOOR_TOPIC = "packcheck/v1/cart/+/floor";
    private static final String MODE_TOPIC = "packcheck/v1/cart/+/mode";

    private MqttClient mqttClient;
    private MqttService service;

    @BeforeEach
    void setUp() throws Exception {

        MqttConfig mqttConfig = new MqttConfig();
        mqttConfig.setBroker("broker");
        mqttConfig.setPort(8883);
        mqttConfig.setUsername("user");
        mqttConfig.setPassword("secret");
        mqttConfig.setClientId("packcheck-test");

        MqttConfig.Topics topics = new MqttConfig.Topics();
        topics.setStatus(STATUS_TOPIC);
        topics.setTask(TASK_TOPIC);
        topics.setFloor(FLOOR_TOPIC);
        topics.setMode(MODE_TOPIC);
        mqttConfig.setTopics(topics);

        mqttClient = mock(MqttClient.class);

        service = new MqttService(
                mqttConfig,
                null,
                null,
                null,
                null,
                null
        );

        Field clientField = MqttService.class.getDeclaredField("mqttClient");
        clientField.setAccessible(true);
        clientField.set(service, mqttClient);
    }

    @Test
    void initialStartupSubscribesToAllRequiredTopics() throws Exception {

        service.subscribeToTopics();

        verify(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(MODE_TOPIC), eq(1));
        verify(mqttClient, times(4)).subscribe(anyString(), anyInt());
    }

    @Test
    void reconnectRestoresAllRequiredTopicSubscriptions() throws Exception {

        service.connectComplete(true, "ssl://broker:8883");

        verify(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(MODE_TOPIC), eq(1));
        verify(mqttClient, times(4)).subscribe(anyString(), anyInt());
    }

    @Test
    void initialConnectCompleteDoesNotDuplicateSubscriptions() throws Exception {

        service.connectComplete(false, "ssl://broker:8883");

        verify(mqttClient, never()).subscribe(anyString(), anyInt());
    }

    @Test
    void reconnectAfterInitialSubscriptionResubscribesExactlyOnce() throws Exception {

        service.subscribeToTopics();
        service.connectComplete(true, "ssl://broker:8883");

        verify(mqttClient, times(2)).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient, times(2)).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient, times(2)).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient, times(2)).subscribe(eq(MODE_TOPIC), eq(1));
        verify(mqttClient, times(8)).subscribe(anyString(), anyInt());
    }
}