package com.hotel.packcheck.mqtt;

import com.hotel.packcheck.config.MqttConfig;
import org.eclipse.paho.mqttv5.client.MqttClient;
import org.eclipse.paho.mqttv5.common.MqttException;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.Test;

import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.RejectedExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

import static org.junit.jupiter.api.Assertions.assertDoesNotThrow;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.anyInt;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.doAnswer;
import static org.mockito.Mockito.doThrow;
import static org.mockito.Mockito.mock;
import static org.mockito.Mockito.times;
import static org.mockito.Mockito.verify;

class MqttServiceSubscriptionTest {

    private static final String STATUS_TOPIC = "packcheck/v1/hotel/+/cart/+/status";
    private static final String TASK_TOPIC = "packcheck/v1/hotel/+/cart/+/task";
    private static final String FLOOR_TOPIC = "packcheck/v1/hotel/+/cart/+/floor";
    private static final String MODE_TOPIC = "packcheck/v1/hotel/+/cart/+/mode";

    private static final int MAX_RETRY_ATTEMPTS = 3;

    private MqttConfig mqttConfig;
    private MqttClient mqttClient;
    private ManualScheduler scheduler;
    private MqttService service;

    @BeforeEach
    void setUp() throws Exception {

        mqttConfig = new MqttConfig();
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
        scheduler = new ManualScheduler();

        service = new MqttService(
                mqttConfig,
                null,
                null,
                null,
                null,
                null,
                scheduler
        );

        setField(service, "mqttClient", mqttClient);
        setField(service, "maxRetryAttempts", MAX_RETRY_ATTEMPTS);
    }

    @Test
    void reconnectSubscribesToAllFourTopics() throws Exception {

        assertDoesNotThrow(() -> service.connectComplete(true, "ssl://broker:8883"));

        verify(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(MODE_TOPIC), eq(1));
        verify(mqttClient, times(4)).subscribe(anyString(), anyInt());
        assertEquals(0, scheduler.pendingCount());
    }

    @Test
    void oneTopicFailureDoesNotSkipOtherTopics() throws Exception {

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .when(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));

        assertDoesNotThrow(() -> service.connectComplete(true, "ssl://broker:8883"));

        verify(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(MODE_TOPIC), eq(1));
        verify(mqttClient, times(4)).subscribe(anyString(), anyInt());
        assertEquals(1, scheduler.pendingCount());
    }

    @Test
    void transientFailureRetriesAndSucceeds() throws Exception {

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .doAnswer(invocation -> null)
                .when(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));

        assertDoesNotThrow(() -> service.connectComplete(true, "ssl://broker:8883"));

        assertEquals(1, scheduler.runPending());

        verify(mqttClient, times(2)).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(MODE_TOPIC), eq(1));
        assertEquals(0, scheduler.pendingCount());
    }

    @Test
    void persistentFailureStopsAfterBoundedAttempts() throws Exception {

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .when(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));

        assertDoesNotThrow(() -> service.connectComplete(true, "ssl://broker:8883"));

        assertEquals(1, scheduler.runPending());
        assertEquals(1, scheduler.runPending());
        assertEquals(0, scheduler.runPending());

        verify(mqttClient, times(MAX_RETRY_ATTEMPTS)).subscribe(eq(STATUS_TOPIC), eq(1));
        assertEquals(0, scheduler.pendingCount());
    }

    @Test
    void secondReconnectCancelsStaleRetriesAndKeepsSingleChain() throws Exception {

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .when(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));

        service.connectComplete(true, "ssl://broker:8883");
        service.connectComplete(true, "ssl://broker:8883");

        verify(mqttClient, times(2)).subscribe(eq(STATUS_TOPIC), eq(1));
        assertEquals(1, scheduler.pendingCount());

        scheduler.forceRun(0);

        verify(mqttClient, times(2)).subscribe(eq(STATUS_TOPIC), eq(1));
        assertEquals(1, scheduler.pendingCount());
    }

    @Test
    void reconnectWaitsForAnInFlightRetrySubscription() throws Exception {

        CountDownLatch retryEnteredSubscribe = new CountDownLatch(1);
        CountDownLatch allowRetryToFinish = new CountDownLatch(1);

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .doAnswer(invocation -> {
                    retryEnteredSubscribe.countDown();
                    assertTrue(allowRetryToFinish.await(5, TimeUnit.SECONDS));
                    return null;
                })
                .when(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));

        service.connectComplete(true, "ssl://broker:8883");

        ExecutorService executor = Executors.newFixedThreadPool(2);
        try {
            Future<?> retry = executor.submit(scheduler::runPending);
            assertTrue(retryEnteredSubscribe.await(5, TimeUnit.SECONDS));

            CountDownLatch reconnectStarted = new CountDownLatch(1);
            Future<?> reconnect = executor.submit(
                    () -> {
                        reconnectStarted.countDown();
                        service.connectComplete(true, "ssl://broker:8883");
                    }
            );
            assertTrue(reconnectStarted.await(5, TimeUnit.SECONDS));
            assertThrows(
                    TimeoutException.class,
                    () -> reconnect.get(100, TimeUnit.MILLISECONDS)
            );

            allowRetryToFinish.countDown();
            retry.get(5, TimeUnit.SECONDS);
            reconnect.get(5, TimeUnit.SECONDS);
        } finally {
            allowRetryToFinish.countDown();
            executor.shutdownNow();
        }

        verify(mqttClient, times(3)).subscribe(eq(STATUS_TOPIC), eq(1));
    }

    @Test
    void shutdownCancelsPendingRetryWork() throws Exception {

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .when(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));

        service.connectComplete(true, "ssl://broker:8883");
        assertEquals(1, scheduler.pendingCount());

        service.shutdown();

        assertTrue(scheduler.shutdown);
        assertEquals(0, scheduler.pendingCount());
        assertEquals(0, scheduler.runPending());

        verify(mqttClient, times(1)).subscribe(eq(STATUS_TOPIC), eq(1));
    }

    @Test
    void shutdownWaitsForInFlightRetryBeforeStoppingScheduler() throws Exception {

        CountDownLatch retryEnteredSubscribe = new CountDownLatch(1);
        CountDownLatch allowRetryToFail = new CountDownLatch(1);

        doThrow(new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION))
                .doAnswer(invocation -> {
                    retryEnteredSubscribe.countDown();
                    assertTrue(allowRetryToFail.await(5, TimeUnit.SECONDS));
                    throw new MqttException(MqttException.REASON_CODE_CLIENT_EXCEPTION);
                })
                .when(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));

        service.connectComplete(true, "ssl://broker:8883");

        ExecutorService executor = Executors.newFixedThreadPool(2);
        try {
            Future<?> retry = executor.submit(scheduler::runPending);
            assertTrue(retryEnteredSubscribe.await(5, TimeUnit.SECONDS));

            CountDownLatch shutdownStarted = new CountDownLatch(1);
            Future<?> shutdown = executor.submit(() -> {
                shutdownStarted.countDown();
                service.shutdown();
            });
            assertTrue(shutdownStarted.await(5, TimeUnit.SECONDS));
            assertThrows(
                    TimeoutException.class,
                    () -> shutdown.get(100, TimeUnit.MILLISECONDS)
            );

            allowRetryToFail.countDown();
            retry.get(5, TimeUnit.SECONDS);
            shutdown.get(5, TimeUnit.SECONDS);
        } finally {
            allowRetryToFail.countDown();
            executor.shutdownNow();
        }

        assertTrue(scheduler.shutdown);
        assertEquals(0, scheduler.pendingCount());
        verify(mqttClient, times(2)).subscribe(eq(STATUS_TOPIC), eq(1));
    }

    @Test
    void legacyTopicsEnabledSubscribesToHotelAndLegacyWildcardsWithoutDuplicates() throws Exception {
        mqttConfig.setLegacyTopicsEnabled(true);

        assertDoesNotThrow(() -> service.connectComplete(true, "ssl://broker:8883"));

        verify(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(MODE_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq("packcheck/v1/cart/+/status"), eq(1));
        verify(mqttClient).subscribe(eq("packcheck/v1/cart/+/task"), eq(1));
        verify(mqttClient).subscribe(eq("packcheck/v1/cart/+/floor"), eq(1));
        verify(mqttClient).subscribe(eq("packcheck/v1/cart/+/mode"), eq(1));
        verify(mqttClient, times(8)).subscribe(anyString(), anyInt());
    }

    @Test
    void reconnectSubscribesToOnlineAndOtaStateWhenConfigured() throws Exception {
        String onlineTopic = "packcheck/v1/hotel/+/cart/+/online";
        String otaStateTopic = "packcheck/v1/hotel/+/cart/+/ota/state";
        mqttConfig.getTopics().setOnline(onlineTopic);
        mqttConfig.getTopics().setOtaState(otaStateTopic);

        assertDoesNotThrow(() -> service.connectComplete(true, "ssl://broker:8883"));

        verify(mqttClient).subscribe(eq(STATUS_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(onlineTopic), eq(1));
        verify(mqttClient).subscribe(eq(otaStateTopic), eq(1));
        verify(mqttClient).subscribe(eq(TASK_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(FLOOR_TOPIC), eq(1));
        verify(mqttClient).subscribe(eq(MODE_TOPIC), eq(1));
        verify(mqttClient, times(6)).subscribe(anyString(), anyInt());
    }

    private static void setField(Object target, String name, Object value) throws Exception {
        Field field = target.getClass().getDeclaredField(name);
        field.setAccessible(true);
        field.set(target, value);
    }

    private static final class ManualScheduler implements MqttService.SubscriptionRetryScheduler {

        private static final class ScheduledTask {

            private final CompletableFuture<?> future = new CompletableFuture<>();
            private final Runnable runnable;
            private final long delaySeconds;
            private boolean cancelled;
            private boolean executed;

            private ScheduledTask(Runnable runnable, long delaySeconds) {
                this.runnable = runnable;
                this.delaySeconds = delaySeconds;
            }
        }

        private final List<ScheduledTask> tasks = new ArrayList<>();
        private volatile boolean shutdown;

        @Override
        public Future<?> schedule(Runnable task, long delaySeconds) {
            if (shutdown) {
                throw new RejectedExecutionException();
            }
            ScheduledTask scheduled = new ScheduledTask(task, delaySeconds);
            tasks.add(scheduled);
            return scheduled.future;
        }

        @Override
        public void shutdownNow() {
            shutdown = true;
            for (ScheduledTask task : tasks) {
                task.cancelled = true;
                task.future.cancel(false);
            }
        }

        private int runPending() {
            List<ScheduledTask> snapshot = new ArrayList<>(tasks);
            int ran = 0;
            for (ScheduledTask task : snapshot) {
                if (!task.cancelled && !task.executed && !task.future.isCancelled()) {
                    task.executed = true;
                    try {
                        task.runnable.run();
                    } finally {
                        task.future.complete(null);
                    }
                    ran++;
                }
            }
            return ran;
        }

        private void forceRun(int index) {
            ScheduledTask task = tasks.get(index);
            task.executed = true;
            try {
                task.runnable.run();
            } finally {
                task.future.complete(null);
            }
        }

        private int pendingCount() {
            int count = 0;
            for (ScheduledTask task : tasks) {
                if (!task.cancelled && !task.executed && !task.future.isCancelled()) {
                    count++;
                }
            }
            return count;
        }
    }
}