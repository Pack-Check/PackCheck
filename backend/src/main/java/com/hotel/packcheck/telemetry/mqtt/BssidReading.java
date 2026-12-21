package com.hotel.packcheck.telemetry.mqtt;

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