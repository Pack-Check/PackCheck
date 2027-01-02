package com.hotel.packcheck.dispatch.domain;

import org.springframework.data.jpa.repository.JpaRepository;
import org.springframework.data.jpa.repository.Modifying;
import org.springframework.data.jpa.repository.Query;

import java.time.Instant;
import java.util.List;
import java.util.Optional;

public interface CartRequestRepository extends JpaRepository<CartRequest, Long> {

    Optional<CartRequest> findByRequestIdAndHotelId(Long requestId, Long hotelId);

    Optional<CartRequest> findByHotelIdAndTaskId(Long hotelId, String taskId);

    Optional<CartRequest> findByActiveCartId(String canonicalCartId);

    boolean existsByHotelIdAndTaskId(Long hotelId, String taskId);

    boolean existsByActiveCartId(String canonicalCartId);

    List<CartRequest> findByEndedAtIsNull();

    /** Active requests plus the ones that ended after the given time, newest first. */
    @Query("""
            select r from CartRequest r
            where r.hotelId = :hotelId and (r.endedAt is null or r.endedAt > :endedAfter)
            order by r.createdAt desc, r.requestId desc
            """)
    List<CartRequest> findActiveAndRecentlyEnded(Long hotelId, Instant endedAfter);

    @Modifying
    @Query("delete from CartRequest r where r.endedAt < :endedBefore")
    int deleteEndedBefore(Instant endedBefore);
}
