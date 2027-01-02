package com.hotel.packcheck.dispatch.service;

import com.hotel.packcheck.dispatch.domain.CartRequest;
import com.hotel.packcheck.dispatch.domain.RequestStatus;
import com.hotel.packcheck.dispatch.dto.CartRequestResponse;
import com.hotel.packcheck.dispatch.exception.CartStillWorkingException;
import com.hotel.packcheck.dispatch.exception.RequestAlreadyEndedException;
import com.hotel.packcheck.telemetry.mqtt.MqttService;
import com.hotel.packcheck.telemetry.state.CartStateStore;
import lombok.RequiredArgsConstructor;
import org.springframework.stereotype.Service;

import java.time.Duration;
import java.time.Instant;
import java.util.List;
import java.util.Locale;
import java.util.Optional;

/** What staff can do with saved requests. Always limited to one hotel. */
@Service
@RequiredArgsConstructor
public class CartRequestService {

    /** Ended requests stay in the list this long, so staff see why one disappeared. */
    static final Duration SHOW_ENDED = Duration.ofMinutes(10);

    private final CartRequestStore store;
    private final CartStateStore cartStates;
    private final MqttService mqttService;

    public List<CartRequestResponse> list(Long hotelId) {
        return store.findActiveAndRecentlyEnded(hotelId, Instant.now().minus(SHOW_ENDED))
                .stream()
                .map(CartRequestResponse::from)
                .toList();
    }

    public Optional<CartRequestResponse> cancel(Long requestId, Long hotelId) {
        return end(requestId, hotelId, RequestStatus.CANCELLED);
    }

    /**
     * For a job that is done although the cart cannot say so, for example with
     * an empty battery or a broken bag sensor.
     *
     * @throws CartStillWorkingException when the cart can complete it itself
     */
    public Optional<CartRequestResponse> complete(Long requestId, Long hotelId) {
        store.findInHotel(requestId, hotelId)
                .filter(CartRequest::isActive)
                .filter(request -> isWorking(request.getCartId()))
                .ifPresent(request -> {
                    throw new CartStillWorkingException();
                });
        return end(requestId, hotelId, RequestStatus.COMPLETED);
    }

    /** Online and without a fault. Unknown (backend just started) does not count as working. */
    private boolean isWorking(String cartId) {
        return cartStates.find(cartId.trim().toUpperCase(Locale.ROOT))
                .filter(state -> Boolean.TRUE.equals(state.online()))
                .filter(state -> !state.updating())
                .filter(state -> "NONE".equals(state.fault()))
                .isPresent();
    }

    /**
     * @return empty when this hotel has no such request
     * @throws RequestAlreadyEndedException when it has ended before
     */
    private Optional<CartRequestResponse> end(Long requestId, Long hotelId, RequestStatus end) {
        return store.endByStaff(requestId, hotelId, end, Instant.now()).map(change -> {
            if (!change.changed()) {
                throw new RequestAlreadyEndedException(change.request().getStatus());
            }
            // Saved first. If this message is lost, the cart's next status repeats it.
            mqttService.publishCancel(change.request().getCartId(), change.request().getTaskId());
            return CartRequestResponse.from(change.request());
        });
    }
}
