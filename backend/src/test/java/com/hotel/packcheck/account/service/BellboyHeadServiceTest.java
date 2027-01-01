package com.hotel.packcheck.account.service;

import com.hotel.packcheck.account.dto.BellboyHeadRegistrationResponse;
import com.hotel.packcheck.account.domain.BellboyHead;
import com.hotel.packcheck.hotel.domain.Hotel;
import com.hotel.packcheck.account.exception.BellboyHeadAlreadyExistsException;
import com.hotel.packcheck.account.domain.BellboyHeadRepository;
import com.hotel.packcheck.hotel.domain.HotelRepository;
import org.hibernate.exception.ConstraintViolationException;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.ArgumentCaptor;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;
import org.springframework.dao.DataIntegrityViolationException;
import org.springframework.security.crypto.password.PasswordEncoder;

import java.util.Optional;

import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertSame;
import static org.junit.jupiter.api.Assertions.assertThrows;
import static org.junit.jupiter.api.Assertions.assertTrue;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.Mockito.never;
import static org.mockito.Mockito.verify;
import static org.mockito.Mockito.verifyNoInteractions;
import static org.mockito.Mockito.when;

@ExtendWith(MockitoExtension.class)
class BellboyHeadServiceTest {

    @Mock
    private BellboyHeadRepository bellboyHeadRepository;

    @Mock
    private HotelRepository hotelRepository;

    @Mock
    private PasswordEncoder passwordEncoder;

    @Test
    void registersBellboyHeadForAuthorizedHotelId() {
        BellboyHeadService service = new BellboyHeadService(
                bellboyHeadRepository,
                hotelRepository,
                passwordEncoder
        );
        Hotel hotel = hotel(1L, "Grand Hotel");

        when(hotelRepository.findById(1L)).thenReturn(Optional.of(hotel));
        when(bellboyHeadRepository.findByHotelHotelId(1L)).thenReturn(Optional.empty());
        when(bellboyHeadRepository.findByLoginId(anyString())).thenReturn(Optional.empty());
        when(passwordEncoder.encode(anyString())).thenReturn("encoded-password");
        when(bellboyHeadRepository.saveAndFlush(any(BellboyHead.class))).thenAnswer(invocation -> {
            BellboyHead saved = invocation.getArgument(0);
            saved.setBellboyHeadId(42L);
            return saved;
        });

        BellboyHeadRegistrationResponse response = service.register(1L);

        assertEquals(42L, response.getBellboyHeadId());
        assertNotNull(response.getLoginId());
        assertTrue(response.getLoginId().startsWith("BBH-"));
        assertNotNull(response.getPassword());

        ArgumentCaptor<BellboyHead> captor = ArgumentCaptor.forClass(BellboyHead.class);
        verify(bellboyHeadRepository).saveAndFlush(captor.capture());
        assertEquals(hotel, captor.getValue().getHotel());
        assertEquals("encoded-password", captor.getValue().getPassword());
        assertEquals(response.getLoginId(), captor.getValue().getLoginId());
    }

    @Test
    void rejectsRegistrationWhenHotelIdIsNullOrInvalid() {
        BellboyHeadService service = new BellboyHeadService(
                bellboyHeadRepository,
                hotelRepository,
                passwordEncoder
        );

        assertThrows(IllegalArgumentException.class, () -> service.register(null));
        assertThrows(IllegalArgumentException.class, () -> service.register(0L));
        assertThrows(IllegalArgumentException.class, () -> service.register(-5L));

        verifyNoInteractions(hotelRepository, bellboyHeadRepository, passwordEncoder);
    }

    @Test
    void rejectsRegistrationWhenHotelNotFound() {
        BellboyHeadService service = new BellboyHeadService(
                bellboyHeadRepository,
                hotelRepository,
                passwordEncoder
        );

        when(hotelRepository.findById(99L)).thenReturn(Optional.empty());

        IllegalArgumentException ex = assertThrows(
                IllegalArgumentException.class,
                () -> service.register(99L)
        );
        assertEquals("Hotel not found.", ex.getMessage());
        verify(bellboyHeadRepository, never()).saveAndFlush(any());
    }

    @Test
    void rejectsDuplicateBellboyHeadForSameHotel() {
        BellboyHeadService service = new BellboyHeadService(
                bellboyHeadRepository,
                hotelRepository,
                passwordEncoder
        );
        Hotel hotel = hotel(1L, "Grand Hotel");

        when(hotelRepository.findById(1L)).thenReturn(Optional.of(hotel));
        when(bellboyHeadRepository.findByHotelHotelId(1L))
                .thenReturn(Optional.of(new BellboyHead()));

        BellboyHeadAlreadyExistsException ex = assertThrows(
                BellboyHeadAlreadyExistsException.class,
                () -> service.register(1L)
        );
        assertEquals("Bellboy Head account already exists for this hotel.", ex.getMessage());
        verify(bellboyHeadRepository, never()).saveAndFlush(any());
    }

    @Test
    void rejectsDatabaseUniquenessRaceAsAlreadyRegistered() {
        BellboyHeadService service = new BellboyHeadService(
                bellboyHeadRepository,
                hotelRepository,
                passwordEncoder
        );
        when(hotelRepository.findById(1L)).thenReturn(Optional.of(hotel(1L, "Grand Hotel")));
        when(bellboyHeadRepository.findByHotelHotelId(1L)).thenReturn(Optional.empty());
        when(bellboyHeadRepository.findByLoginId(anyString())).thenReturn(Optional.empty());
        when(passwordEncoder.encode(anyString())).thenReturn("encoded-password");
        ConstraintViolationException constraintViolation =
                new ConstraintViolationException(
                        "duplicate hotel Bellboy Head",
                        null,
                        "uk_bellboy_head_hotel"
                );
        DataIntegrityViolationException integrityViolation =
                new DataIntegrityViolationException(
                        "unique constraint violated",
                        constraintViolation
                );
        when(bellboyHeadRepository.saveAndFlush(any(BellboyHead.class)))
                .thenThrow(integrityViolation);

        BellboyHeadAlreadyExistsException exception = assertThrows(
                BellboyHeadAlreadyExistsException.class,
                () -> service.register(1L)
        );

        assertEquals("Bellboy Head account already exists for this hotel.", exception.getMessage());
        assertSame(integrityViolation, exception.getCause());
    }

    private static Hotel hotel(Long id, String name) {
        Hotel hotel = new Hotel();
        hotel.setHotelId(id);
        hotel.setHotelName(name);
        return hotel;
    }
}
