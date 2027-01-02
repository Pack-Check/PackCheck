package com.hotel.packcheck.dispatch.service;

import org.springframework.stereotype.Component;

import java.util.Map;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

/**
 * Lets the thread that sent a task wait for the cart's answer, which arrives on
 * the MQTT thread. Kept in memory: it only works inside one running backend.
 */
@Component
public class CartAnswers {

    /** @param refused the cart's reason, or null when it took the task */
    public record Answer(String refused) {
    }

    private record Key(String canonicalCartId, String taskId) {
    }

    private final Map<Key, CompletableFuture<Answer>> waiting = new ConcurrentHashMap<>();

    /** Start waiting <b>before</b> sending, so a fast answer is not missed. */
    public Waiter expect(String canonicalCartId, String taskId) {
        Key key = new Key(canonicalCartId, taskId);
        CompletableFuture<Answer> answer = new CompletableFuture<>();
        waiting.put(key, answer);
        return new Waiter(key, answer);
    }

    public void received(String canonicalCartId, String taskId, String refused) {
        CompletableFuture<Answer> answer = waiting.get(new Key(canonicalCartId, taskId));
        if (answer != null) {
            answer.complete(new Answer(refused));
        }
    }

    public final class Waiter implements AutoCloseable {

        private final Key key;
        private final CompletableFuture<Answer> answer;

        private Waiter(Key key, CompletableFuture<Answer> answer) {
            this.key = key;
            this.answer = answer;
        }

        /** @throws TimeoutException when the cart did not answer in time */
        public Answer await(long timeoutMs) throws InterruptedException, TimeoutException {
            try {
                return answer.get(timeoutMs, TimeUnit.MILLISECONDS);
            } catch (ExecutionException exception) {
                throw new IllegalStateException(exception.getCause()); // never completed exceptionally
            }
        }

        @Override
        public void close() {
            waiting.remove(key, answer);
        }
    }
}
