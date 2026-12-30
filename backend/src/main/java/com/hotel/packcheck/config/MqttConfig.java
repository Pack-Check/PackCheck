package com.hotel.packcheck.config;

import org.springframework.boot.context.properties.ConfigurationProperties;

@ConfigurationProperties(prefix = "mqtt")
public class MqttConfig {

    private String broker;
    private int port;
    private String username;
    private String password;
    private String clientId;
    private boolean allowSharedCredentials = false;
    private boolean legacyTopicsEnabled = false;
    private long taskAckTimeoutMs = 3000L;

    private Topics topics = new Topics();

    public String getBroker() {
        return broker;
    }

    public void setBroker(String broker) {
        this.broker = broker;
    }

    public int getPort() {
        return port;
    }

    public void setPort(int port) {
        this.port = port;
    }

    public String getUsername() {
        return username;
    }

    public void setUsername(String username) {
        this.username = username;
    }

    public String getPassword() {
        return password;
    }

    public void setPassword(String password) {
        this.password = password;
    }

    public String getClientId() {
        return clientId;
    }

    public void setClientId(String clientId) {
        this.clientId = clientId;
    }

    public boolean isAllowSharedCredentials() {
        return allowSharedCredentials;
    }

    public void setAllowSharedCredentials(boolean allowSharedCredentials) {
        this.allowSharedCredentials = allowSharedCredentials;
    }

    public boolean isLegacyTopicsEnabled() {
        return legacyTopicsEnabled;
    }

    public void setLegacyTopicsEnabled(boolean legacyTopicsEnabled) {
        this.legacyTopicsEnabled = legacyTopicsEnabled;
    }

    public long getTaskAckTimeoutMs() {
        return taskAckTimeoutMs;
    }

    public void setTaskAckTimeoutMs(long taskAckTimeoutMs) {
        this.taskAckTimeoutMs = taskAckTimeoutMs;
    }

    public Topics getTopics() {
        return topics;
    }

    public void setTopics(Topics topics) {
        this.topics = topics;
    }

    public static class Topics {

        private String status;
        private String online;
        private String otaState;
        private String task;
        private String floor;
        private String mode;

        public String getStatus() {
            return status;
        }

        public void setStatus(String status) {
            this.status = status;
        }

        public String getOnline() {
            return online;
        }

        public void setOnline(String online) {
            this.online = online;
        }

        public String getOtaState() {
            return otaState;
        }

        public void setOtaState(String otaState) {
            this.otaState = otaState;
        }

        public String getTask() {
            return task;
        }

        public void setTask(String task) {
            this.task = task;
        }

        public String getFloor() {
            return floor;
        }

        public void setFloor(String floor) {
            this.floor = floor;
        }

        public String getMode() {
            return mode;
        }

        public void setMode(String mode) {
            this.mode = mode;
        }
    }
}