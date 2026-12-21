package com.hotel.packcheck.dispatch.dto;

import com.hotel.packcheck.dispatch.domain.TaskType;

public class TaskRequest {

    private String cartId;
    private int requestedFloor;
    private String requestedRoom;
    private TaskType taskType;
    private String taskId;

    public String getCartId() {
        return cartId;
    }

    public void setCartId(String cartId) {
        this.cartId = cartId;
    }

    public int getRequestedFloor() {
        return requestedFloor;
    }

    public void setRequestedFloor(int requestedFloor) {
        this.requestedFloor = requestedFloor;
    }

    public String getRequestedRoom() {
        return requestedRoom;
    }

    public void setRequestedRoom(String requestedRoom) {
        this.requestedRoom = requestedRoom;
    }

    public TaskType getTaskType() {
        return taskType;
    }

    public void setTaskType(TaskType taskType) {
        this.taskType = taskType;
    }

    public String getTaskId() {
        return taskId;
    }

    public void setTaskId(String taskId) {
        this.taskId = taskId;
    }
}