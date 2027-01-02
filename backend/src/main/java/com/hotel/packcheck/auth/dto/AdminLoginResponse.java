package com.hotel.packcheck.auth.dto;

import lombok.AllArgsConstructor;
import lombok.Getter;

@Getter
@AllArgsConstructor
public class AdminLoginResponse {

    private String token;
    private String userName;
    private String hotelName;
    private Long hotelId;

    public AdminLoginResponse(String token, String userName, String hotelName) {
        this(token, userName, hotelName, null);
    }
}