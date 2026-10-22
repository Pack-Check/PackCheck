package com.hotel.packcheck.dto;

import lombok.Getter;
import lombok.NoArgsConstructor;
import lombok.Setter;

@Getter
@Setter
@NoArgsConstructor
public class BssidReading {

    private String mac;

    private int rssi;
}