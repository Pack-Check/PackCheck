# PackCheck cart firmware (ESP-IDF v6.1)

Build, flash and watch the log (in the ESP-IDF Terminal):

    idf.py -p COM7 flash monitor

Close the monitor with Ctrl+]. After editing sdkconfig.defaults or
partitions.csv run `idf.py fullclean` first.

Layout:
  main/board     pin map
  main/core      startup, app task (10 ms loop), diagnostics
  main/drivers   hardware: buttons, buzzer, I2C, MPU6050, VL53L0X,
                 fuel gauge, ILI9341 TFT
  main/services  motion, battery, TOF filtering, calibration, occupancy
  main/ui        screen pages, drawing, display power (own UI task)
  main/app       task state machine (bellboy jobs)
  tools/         gen_fonts.py (regenerates main/ui/fonts, rarely needed)
connectivity/ (Wi-Fi, MQTT, OTA, BLE floor) is added in later steps.

## Provisioning a cart (once, over USB)

In the serial monitor (`idf.py -p COMx monitor`) type:

    provision

and answer: cart ID, broker host, broker port (8883), MQTT username,
MQTT password. Enter keeps the current value, Ctrl+C cancels.
`show` prints the settings (password hidden), `clear` erases them.
Stored in flash; survives firmware and OTA updates.

## MQTT messages (backend contract)

Topics (`<id>` = cart ID):

| Topic | Direction | Payload |
|---|---|---|
| `packcheck/v1/cart/<id>/task`   | backend -> cart | `{"requestedFloor":4,"requestedRoom":"412","taskType":"Check-out","taskId":"T-1042"}` or `{"action":"cancel","taskId":"T-1042"}` |
| `packcheck/v1/cart/<id>/mode`   | backend -> cart (publish RETAINED) | `{"mode":"MAINTENANCE"}` / `{"mode":"ACTIVE"}` |
| `packcheck/v1/cart/<id>/status` | cart -> backend | `{"taskStatus":"IN_PROGRESS","taskId":"T-1042","occupancy":"OCCUPIED","floor":-1,"battery":-1,"fault":"NONE"}` |
| `packcheck/v1/cart/<id>/online` | cart/broker -> backend | `{"online":true}` on connect, `{"online":false}` from the broker (Last Will) ~45 s after the cart vanishes. Retained. |

Status is sent only when something changes. Extra fields: `refused`
(BUSY / NOT_READY / MAINTENANCE, once, after a refused request) and
`fw` + `rssi` (first status after each connect). When `fault` is not
NONE, ignore `occupancy`. `floor` / `battery` = -1 means unknown.

Hello (first status after each connect) adds `fw`, `rssi`, `up` (seconds
since boot; `up` smaller than a task's age = the cart rebooted and lost it).
Task events that happen while offline are queued (16, RAM) and sent after
the reconnect with `ago` (seconds since the event). Tasks must never be
published with Retain: the cart ignores retained task messages.

Occupancy timing: during a task every change is sent at once; while
idle it is checked every 30 s and sent only if it changed. The first
status after a connect waits 1.5 s so a retained mode is applied first.

## External components

`main/idf_component.yml` pulls the MQTT client and cJSON from the
Espressif component registry on the first build (internet needed
once). Commit `dependencies.lock`; do not commit `managed_components/`.
