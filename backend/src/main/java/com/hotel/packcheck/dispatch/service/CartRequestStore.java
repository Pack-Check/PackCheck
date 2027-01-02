package com.hotel.packcheck.dispatch.service;

import com.hotel.packcheck.dispatch.domain.CartRequest;
import com.hotel.packcheck.dispatch.domain.CartRequestRepository;
import com.hotel.packcheck.dispatch.domain.FailureReason;
import com.hotel.packcheck.dispatch.domain.RequestStatus;
import jakarta.persistence.EntityManager;
import jakarta.persistence.LockModeType;
import lombok.RequiredArgsConstructor;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.time.Instant;
import java.util.List;
import java.util.Optional;

/**
 * Saves and changes requests. Nothing here talks to a cart.
 *
 * <p>Every change locks the row first and reads it again, because staff, the
 * cart and the watchdog can change the same request at the same moment.
 * Callers send messages to the cart only after the change is saved.
 */
@Service
@RequiredArgsConstructor
public class CartRequestStore {

    private final CartRequestRepository repository;
    private final EntityManager entityManager;

    // ---------------------------------------------------------------------
    // New requests
    // ---------------------------------------------------------------------

    /**
     * @throws org.springframework.dao.DataIntegrityViolationException when the cart
     *         already has an active request or the task ID was used before
     */
    @Transactional
    public CartRequest save(CartRequest request) {
        return repository.saveAndFlush(request);
    }

    /** Saves an attempt that was refused before anything was sent to the cart. */
    @Transactional
    public void saveRefused(CartRequest request, FailureReason reason) {
        // A web request shares one Hibernate session: drop what a failed save left in it.
        entityManager.clear();
        request.fail(reason, request.getCreatedAt());
        repository.saveAndFlush(request);
    }

    @Transactional(readOnly = true)
    public boolean cartHasActiveRequest(String canonicalCartId) {
        return repository.existsByActiveCartId(canonicalCartId);
    }

    @Transactional(readOnly = true)
    public boolean isTaskIdUsed(Long hotelId, String taskId) {
        return repository.existsByHotelIdAndTaskId(hotelId, taskId);
    }

    // ---------------------------------------------------------------------
    // Reading
    // ---------------------------------------------------------------------

    @Transactional(readOnly = true)
    public List<CartRequest> findActiveAndRecentlyEnded(Long hotelId, Instant endedAfter) {
        return repository.findActiveAndRecentlyEnded(hotelId, endedAfter);
    }

    @Transactional(readOnly = true)
    public Optional<CartRequest> findInHotel(Long requestId, Long hotelId) {
        return repository.findByRequestIdAndHotelId(requestId, hotelId);
    }

    @Transactional(readOnly = true)
    public List<CartRequest> findActive() {
        return repository.findByEndedAtIsNull();
    }

    // ---------------------------------------------------------------------
    // Staff
    // ---------------------------------------------------------------------

    /** @param changed false when the request had already ended */
    public record StaffChange(CartRequest request, boolean changed) {
    }

    /** Empty when this hotel has no such request. */
    @Transactional
    public Optional<StaffChange> endByStaff(Long requestId, Long hotelId, RequestStatus end, Instant now) {
        return repository.findByRequestIdAndHotelId(requestId, hotelId).map(request -> {
            lock(request);
            if (!request.isActive()) {
                return new StaffChange(request, false);
            }
            if (end == RequestStatus.COMPLETED) {
                request.complete(now);
            } else {
                request.cancel(now);
            }
            return new StaffChange(request, true);
        });
    }

    // ---------------------------------------------------------------------
    // Cart messages
    // ---------------------------------------------------------------------

    /**
     * The cart is working on a task.
     *
     * @return the request when it has already ended here, so the cart must be told to stop
     */
    @Transactional
    public Optional<CartRequest> cartReports(
            Long hotelId, String canonicalCartId, String taskId, RequestStatus reported, Instant occurredAt) {

        CartRequest request = find(hotelId, canonicalCartId, taskId).orElse(null);
        if (request == null) {
            return Optional.empty();
        }

        if (request.isActive()) {
            // A message that waited on the cart says nothing about the cart now
            if (request.getIdleSince() != null && !occurredAt.isBefore(request.getIdleSince())) {
                request.cartIsNotIdle();
            }
            request.advanceTo(reported, occurredAt);
            return Optional.empty();
        }

        if (reported == RequestStatus.COMPLETED) {
            if (request.getFailureReason() == FailureReason.TASK_LOST) {
                request.complete(occurredAt); // it was done, the message was only late
            }
            return Optional.empty();
        }
        return Optional.of(request);
    }

    @Transactional
    public void cartRefused(Long hotelId, String canonicalCartId, String taskId,
                            FailureReason reason, Instant now) {
        find(hotelId, canonicalCartId, taskId)
                .filter(request -> request.getStatus() == RequestStatus.SENT)
                .ifPresent(request -> request.fail(reason, now));
    }

    /** The cart has no task. Before its first answer that is normal. */
    @Transactional
    public void cartIsIdle(String canonicalCartId, Instant occurredAt, Instant now) {
        repository.findByActiveCartId(canonicalCartId).ifPresent(request -> {
            lock(request);
            if (request.isActive()
                    && request.getStatus() != RequestStatus.SENT
                    && !occurredAt.isBefore(request.getStatusChangedAt())) {
                request.cartIsIdle(now);
            }
        });
    }

    // ---------------------------------------------------------------------
    // Timeouts and removal
    // ---------------------------------------------------------------------

    /**
     * Fails the request only if it is still in the given status.
     *
     * @return false when something else changed it first
     */
    @Transactional
    public boolean failIfStill(Long requestId, RequestStatus expected, FailureReason reason, Instant now) {
        return repository.findById(requestId).map(request -> {
            lock(request);
            if (request.getStatus() != expected) {
                return false;
            }
            request.fail(reason, now);
            return true;
        }).orElse(false);
    }

    @Transactional
    public boolean failIfIdleSince(Long requestId, Instant idleBefore, Instant now) {
        return repository.findById(requestId).map(request -> {
            lock(request);
            if (!request.isActive() || request.getIdleSince() == null
                    || request.getIdleSince().isAfter(idleBefore)) {
                return false;
            }
            request.fail(FailureReason.TASK_LOST, now);
            return true;
        }).orElse(false);
    }

    /** @return the request that was active on the removed cart */
    @Transactional
    public Optional<CartRequest> cartRemoved(String canonicalCartId, Instant now) {
        return repository.findByActiveCartId(canonicalCartId).map(request -> {
            lock(request);
            if (!request.isActive()) {
                return null;
            }
            request.fail(FailureReason.CART_REMOVED, now);
            return request;
        });
    }

    @Transactional
    public int deleteEndedBefore(Instant endedBefore) {
        return repository.deleteEndedBefore(endedBefore);
    }

    private Optional<CartRequest> find(Long hotelId, String canonicalCartId, String taskId) {
        Optional<CartRequest> request = repository.findByHotelIdAndTaskId(hotelId, taskId)
                .filter(found -> found.isForCart(canonicalCartId));
        request.ifPresent(this::lock);
        return request;
    }

    /** Locks the row and loads its current content, not the copy this session may hold. */
    private void lock(CartRequest request) {
        entityManager.refresh(request, LockModeType.PESSIMISTIC_WRITE);
    }
}
