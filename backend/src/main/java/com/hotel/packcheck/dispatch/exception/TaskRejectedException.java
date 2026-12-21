package com.hotel.packcheck.dispatch.exception;

public class TaskRejectedException extends RuntimeException {

    private final String reason;
    private final String taskId;

    public TaskRejectedException(String message, String reason) {
        this(message, reason, null);
    }

    public TaskRejectedException(String message, String reason, String taskId) {
        super(message);
        this.reason = reason;
        this.taskId = taskId;
    }

    public String getReason() {
        return reason;
    }

    public String getTaskId() {
        return taskId;
    }
}
