package com.hotel.packcheck.telemetry.mqtt;

import java.util.List;

public class CartStatusMessage {

    private Long hotelId;
    private String cartId;
    private String taskId;
    private String taskStatus;
    private String refused;
    private String occupancy;
    private String motion;
    private int battery;
    private List<BssidReading> bssids;

    public Long getHotelId() {
        return hotelId;
    }

    public void setHotelId(Long hotelId) {
        this.hotelId = hotelId;
    }

    public String getCartId() {
        return cartId;
    }

    public void setCartId(String cartId) {
        this.cartId = cartId;
    }

    public String getTaskId() {
        return taskId;
    }

    public void setTaskId(String taskId) {
        this.taskId = taskId;
    }

    public String getTaskStatus() {
        return taskStatus;
    }

    public void setTaskStatus(String taskStatus) {
        this.taskStatus = taskStatus;
    }

    public String getRefused() {
        return refused;
    }

    public void setRefused(String refused) {
        this.refused = refused;
    }

    public String getOccupancy() {
        return occupancy;
    }

    public void setOccupancy(String occupancy) {
        this.occupancy = occupancy;
    }

    public String getMotion() {
        return motion;
    }

    public void setMotion(String motion) {
        this.motion = motion;
    }

    public int getBattery() {
        return battery;
    }

    public void setBattery(int battery) {
        this.battery = battery;
    }
    public List<BssidReading> getBssids() {
        return bssids;
    }

    public void setBssids(List<BssidReading> bssids) {
        this.bssids = bssids;
    }


}