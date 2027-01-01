package com.hotel.packcheck.account.service;

import com.hotel.packcheck.account.domain.BellboyHead;
import com.hotel.packcheck.account.domain.BellboyHeadRepository;
import com.hotel.packcheck.account.dto.BellboyHeadRegistrationResponse;
import com.hotel.packcheck.account.exception.BellboyHeadAlreadyExistsException;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.hotel.domain.HotelRepository;
import org.hibernate.exception.ConstraintViolationException;
import org.springframework.dao.DataIntegrityViolationException;
import org.springframework.security.crypto.password.PasswordEncoder;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.security.SecureRandom;

@Service
public class BellboyHeadService {

    private final BellboyHeadRepository bellboyHeadRepository;
    private final HotelRepository hotelRepository;
    private final PasswordEncoder passwordEncoder;

    private final SecureRandom secureRandom = new SecureRandom();

    public BellboyHeadService(
            BellboyHeadRepository bellboyHeadRepository,
            HotelRepository hotelRepository,
            PasswordEncoder passwordEncoder) {

        this.bellboyHeadRepository = bellboyHeadRepository;
        this.hotelRepository = hotelRepository;
        this.passwordEncoder = passwordEncoder;
    }

    @Transactional
    public BellboyHeadRegistrationResponse register(Long hotelId) {

        if (hotelId == null || hotelId <= 0) {
            throw new IllegalArgumentException(
                    "Hotel must not be null."
            );
        }

        Hotel hotel = hotelRepository
                .findById(hotelId)
                .orElseThrow(() ->
                        new IllegalArgumentException(
                                "Hotel not found."
                        ));

        /*
         * Only one operational Bellboy Head account
         * should exist for a hotel.
         */
        if (bellboyHeadRepository
                .findByHotelHotelId(hotel.getHotelId())
                .isPresent()) {

            throw new BellboyHeadAlreadyExistsException(
                    "Bellboy Head account already exists for this hotel."
            );
        }

        String loginId = generateLoginId();
        String rawPassword = generatePassword();

        BellboyHead bellboyHead = new BellboyHead();

        bellboyHead.setLoginId(loginId);
        bellboyHead.setPassword(
                passwordEncoder.encode(rawPassword)
        );
        bellboyHead.setHotel(hotel);

        BellboyHead saved;
        try {
            saved = bellboyHeadRepository.saveAndFlush(bellboyHead);
        } catch (DataIntegrityViolationException exception) {
            if (isHotelUniquenessViolation(exception)) {
                throw new BellboyHeadAlreadyExistsException(
                        "Bellboy Head account already exists for this hotel.",
                        exception
                );
            }
            throw exception;
        }

        return new BellboyHeadRegistrationResponse(
                saved.getBellboyHeadId(),
                loginId,
                rawPassword
        );
    }

    private static boolean isHotelUniquenessViolation(Throwable exception) {
        for (Throwable cause = exception; cause != null; cause = cause.getCause()) {
            if (cause instanceof ConstraintViolationException constraint
                    && "uk_bellboy_head_hotel".equals(constraint.getConstraintName())) {
                return true;
            }
        }
        return false;
    }

    private String generateLoginId() {

        String loginId;

        do {
            loginId = "BBH-" + randomAlphaNumeric(6);
        } while (
                bellboyHeadRepository
                        .findByLoginId(loginId)
                        .isPresent()
        );

        return loginId;
    }

    private String generatePassword() {

        return randomAlphaNumeric(10)
                + "@"
                + (secureRandom.nextInt(90) + 10);
    }

    private String randomAlphaNumeric(int length) {

        final String characters =
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                        + "abcdefghijklmnopqrstuvwxyz"
                        + "0123456789";

        StringBuilder result =
                new StringBuilder(length);

        for (int i = 0; i < length; i++) {
            result.append(
                    characters.charAt(
                            secureRandom.nextInt(
                                    characters.length()
                            )
                    )
            );
        }

        return result.toString();
    }
    @Transactional
    public void deleteBellboyHead(
            String loginId,
            Long hotelId) {

        BellboyHead bellboyHead =
                bellboyHeadRepository
                        .findByLoginIdWithHotel(loginId)
                        .orElseThrow(() ->
                                new IllegalArgumentException(
                                        "Bellboy Head not found."
                                ));

        if (!bellboyHead.getHotel()
                .getHotelId()
                .equals(hotelId)) {

            throw new IllegalArgumentException(
                    "Bellboy Head does not belong to this hotel."
            );
        }

        bellboyHeadRepository.delete(bellboyHead);
    }
}