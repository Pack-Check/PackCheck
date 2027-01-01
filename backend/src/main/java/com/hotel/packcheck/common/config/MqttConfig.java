package com.hotel.packcheck.common.config;

import lombok.Getter;
import lombok.Setter;
import org.springframework.boot.context.properties.ConfigurationProperties;

/** Broker settings. The topics are part of the cart contract: see {@code CartTopic}. */
@ConfigurationProperties(prefix = "mqtt")
@Getter
@Setter
public class MqttConfig {

    private String broker;
    private int port;
    private String username;
    private String password;
    private String clientId;
    private long taskAckTimeoutMs = 3000L;
}
