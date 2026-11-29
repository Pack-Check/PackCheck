package com.hotel.packcheck.mqtt;

import com.hotel.packcheck.config.MqttConfig;
import org.eclipse.paho.mqttv5.client.MqttClient;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.junit.jupiter.api.AfterEach;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import java.lang.reflect.Field;

import static org.junit.jupiter.api.Assertions.assertDoesNotThrow;
import static org.mockito.ArgumentMatchers.anyInt;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.doAnswer;
import static org.mockito.Mockito.doThrow;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.timeout;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;

class MqttServiceSubscriptionTest {

    private static final String STATUS_TOPIC = "packcheck/v1/cart/+/status";
    private static final String TASK_TOPIC = "packcheck/v1/cart/+/task";
    private static final String FLOOR_TOPIC = "packcheck/v1/cart/+/floor";
    private static final String MODE_TOPIC = "packcheck/v1/cart/+/mode";

    private static final int MAX_RETRY_ATTEMPTS = 3;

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

        setField(service, "mqttClient", mqttClient);
        setField(service, "retryDelaySeconds", 0L);
        setField(service, "maxRetryAttempts", MAX_RETRY_ATTEMPTS);
    }

    @AfterEach
    void tearDown() {
        service.shutdown();
    }

    @Test
    void reconnectSubscribesToAllRequiredTopics() throws Exception {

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
    void reconnectResubscribesExactlyOncePerReconnect() throws Exception {

        service.connectComplete(true, "ssl://broker:8883");
        service.connectComplete(true, "ssl://broker:8883");

        verify(mqttClient, times(2)).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient, times(2)).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient, times(2)).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient, times(2)).subscribe(eq(MODE_TOPIC), eq(1));
        verify(mqttClient, times(8)).subscribe(anyString(), anyInt());
    }

    @Test
    void reconnectFailureIsHandledSafelyAndBounded() throws Exception {

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .when(mqttClient).subscribe(anyString(), anyInt());

        assertDoesNotThrow(() -> service.connectComplete(true, "ssl://broker:8883"));

        verify(mqttClient, timeout(5000).times(MAX_RETRY_ATTEMPTS))
                .subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient, never()).subscribe(eq(TASK_TOPIC), eq(1));
    }

    @Test
    void reconnectRetriesAndSucceedsAfterTransientFailure() throws Exception {

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .doAnswer(invocation -> null)
                .when(mqttClient).subscribe(anyString(), anyInt());

        assertDoesNotThrow(() -> service.connectComplete(true, "ssl://broker:8883"));

        verify(mqttClient, timeout(5000).times(2)).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient, timeout(5000)).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient, timeout(5000)).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient, timeout(5000)).subscribe(eq(MODE_TOPIC), eq(1));
    }

    private static void setField(Object target, String name, Object value) throws Exception {
        Field field = target.getClass().getDeclaredField(name);
        field.setAccessible(true);
        field.set(target, value);
    }
}