package com.hotel.packcheck.dispatch.domain;

import jakarta.persistence.Column;
import jakarta.persistence.Entity;
import jakarta.persistence.EnumType;
import jakarta.persistence.Enumerated;
import jakarta.persistence.GeneratedValue;
import jakarta.persistence.GenerationType;
import jakarta.persistence.Id;
import jakarta.persistence.Index;
import jakarta.persistence.Table;
import jakarta.persistence.UniqueConstraint;
import lombok.AccessLevel;
import lombok.Getter;
import lombok.NoArgsConstructor;

import java.time.Instant;
import java.util.Locale;

/**
 * One request that staff sent to a cart, from Send until it ends.
 *
 * <p>There are no setters on purpose: the status, its times and
 * {@code activeCartId} must always change together.
 */
@Entity
@Table(
        name = "cart_requests",
        uniqueConstraints = {
                @UniqueConstraint(name = "uk_cart_requests_active_cart", columnNames = "active_cart_id"),
                @UniqueConstraint(name = "uk_cart_requests_hotel_task", columnNames = {"hotel_id", "task_id"})
        },
        indexes = {
                @Index(name = "idx_cart_requests_hotel_ended", columnList = "hotel_id, ended_at"),
                @Index(name = "idx_cart_requests_ended", columnList = "ended_at")
        }
)
@Getter
@NoArgsConstructor(access = AccessLevel.PROTECTED)
public class CartRequest {

    public static final int MAX_ROOM_LENGTH = 4;

    @Id
    @GeneratedValue(strategy = GenerationType.IDENTITY)
    private Long requestId;

    @Column(name = "hotel_id", nullable = false, updatable = false)
    private Long hotelId;

    @Column(name = "cart_id", nullable = false, updatable = false, length = 64)
    private String cartId;

    /** The cart this request occupies; null once it has ended. Unique in the database. */
    @Column(name = "active_cart_id", length = 64)
    private String activeCartId;

    @Column(name = "task_id", nullable = false, updatable = false, length = 39)
    private String taskId;

    @Column(name = "requested_floor", nullable = false, updatable = false)
    private int requestedFloor;

    @Column(name = "requested_room", nullable = false, updatable = false, length = MAX_ROOM_LENGTH)
    private String requestedRoom;

    @Enumerated(EnumType.STRING)
    @Column(name = "task_type", nullable = false, updatable = false, length = 16)
    private TaskType taskType;

    @Enumerated(EnumType.STRING)
    @Column(name = "status", nullable = false, length = 32)
    private RequestStatus status;

    @Enumerated(EnumType.STRING)
    @Column(name = "failure_reason", length = 32)
    private FailureReason failureReason;

    @Column(name = "created_at", nullable = false, updatable = false)
    private Instant createdAt;

    @Column(name = "accepted_at")
    private Instant acceptedAt;

    @Column(name = "started_at")
    private Instant startedAt;

    @Column(name = "reached_guest_at")
    private Instant reachedGuestAt;

    @Column(name = "ended_at")
    private Instant endedAt;

    @Column(name = "status_changed_at", nullable = false)
    private Instant statusChangedAt;

    /** Since when the cart says IDLE although this request is active. */
    @Column(name = "idle_since")
    private Instant idleSince;

    public CartRequest(
            Long hotelId,
            String cartId,
            String taskId,
            int requestedFloor,
            String requestedRoom,
            TaskType taskType,
            Instant now) {

        this.hotelId = hotelId;
        this.cartId = cartId;
        this.activeCartId = canonical(cartId);
        this.taskId = taskId;
        this.requestedFloor = requestedFloor;
        this.requestedRoom = requestedRoom;
        this.taskType = taskType;
        this.status = RequestStatus.SENT;
        this.createdAt = now;
        this.statusChangedAt = now;
    }

    public boolean isActive() {
        return !status.isFinal();
    }

    public boolean isForCart(String canonicalCartId) {
        return canonical(cartId).equals(canonicalCartId);
    }

    /** The cart reports the next step. Older or repeated steps change nothing. */
    public void advanceTo(RequestStatus next, Instant at) {
        if (!isActive() || !next.isAfter(status)) {
            return;
        }
        switch (next) {
            case WAITING -> acceptedAt = at;
            case IN_PROGRESS -> startedAt = at;
            case CART_REACHED_GUEST -> reachedGuestAt = at;
            case COMPLETED -> {
                complete(at);
                return;
            }
            default -> {
            }
        }
        status = next;
        statusChangedAt = at;
    }

    public void complete(Instant at) {
        end(RequestStatus.COMPLETED, null, at);
    }

    public void cancel(Instant at) {
        end(RequestStatus.CANCELLED, null, at);
    }

    public void fail(FailureReason reason, Instant at) {
        end(RequestStatus.FAILED, reason, at);
    }

    public void cartIsIdle(Instant now) {
        if (idleSince == null) {
            idleSince = now;
        }
    }

    public void cartIsNotIdle() {
        idleSince = null;
    }

    private void end(RequestStatus finalStatus, FailureReason reason, Instant at) {
        status = finalStatus;
        failureReason = reason;
        statusChangedAt = at;
        endedAt = at;
        activeCartId = null;
        idleSince = null;
    }

    private static String canonical(String cartId) {
        return cartId.trim().toUpperCase(Locale.ROOT);
    }
}
