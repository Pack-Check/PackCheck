package com.hotel.packcheck.account.service;

import com.hotel.packcheck.account.domain.Admin;
import com.hotel.packcheck.account.domain.AdminRepository;
import com.hotel.packcheck.hotel.domain.Hotel;
import org.springframework.security.crypto.password.PasswordEncoder;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

/**
 * Owns admin accounts. Other modules create or look up admins through
 * this service instead of using {@link AdminRepository} directly.
 */
@Service
public class AdminService {

    private final AdminRepository adminRepository;
    private final PasswordEncoder passwordEncoder;

    public AdminService(
            AdminRepository adminRepository,
            PasswordEncoder passwordEncoder) {

        this.adminRepository = adminRepository;
        this.passwordEncoder = passwordEncoder;
    }

    @Transactional(readOnly = true)
    public boolean emailExists(String email) {
        return adminRepository.existsByEmail(email);
    }

    /**
     * Creates the admin for a hotel. The raw password is hashed here.
     */
    @Transactional
    public Admin createAdmin(
            String name,
            String email,
            String rawPassword,
            Hotel hotel) {

        if (emailExists(email)) {
            throw new IllegalArgumentException(
                    "An admin with this email already exists."
            );
        }

        Admin admin = new Admin();

        admin.setName(name);
        admin.setEmail(email);
        admin.setPassword(passwordEncoder.encode(rawPassword));
        admin.setHotel(hotel);

        return adminRepository.save(admin);
    }
}
