package com.hotel.packcheck.auth.dto;

import lombok.AllArgsConstructor;
import lombok.Getter;

@Getter
@AllArgsConstructor
public class BellboyHeadLoginResponse {

    private String token;
    private String userName;
    private String hotelName;
    private Long hotelId;

    public BellboyHeadLoginResponse(String token, String userName, String hotelName) {
        this(token, userName, hotelName, null);
    }
}