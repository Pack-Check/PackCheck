# logic/

Pure decision rules, header-only. No ESP-IDF, FreeRTOS, NVS or
driver includes: only the C++ standard library.

Why a separate folder: these rules decide what the cart does
(floor, occupancy, calibration, task IDs), and they are the parts
that can be unit-tested on a PC without the cart. The services
call them; `firmware/test/host/` tests them.

Rule for this folder: if a header here needs an ESP-IDF include,
it belongs in `services/` or `net/` instead.

| Header | Used by | Rule |
|---|---|---|
| `top_n.h` | `services/ble_scan.cpp` | keep the N strongest entries |
| `floor_rule.h` | `services/floor_detect.cpp`, `services/beacons.*`, `services/ble_scan.cpp` | floor range, best beacon per floor, sticky floor decision |
| `occupancy_rule.h` | `services/occupancy.cpp` | does one sensor see a load |
| `calibration_rule.h` | `services/calibration.cpp` | empty-cart baseline per sensor |
| `task_id.h` | `net/mqtt_link.cpp`, `net/net_bus.h`, `app/task.h` | taskId size limit |
| `task_refusal.h` | `core/app_task.cpp`, `net/mqtt_link.cpp` | rejected taskId correlation and reconnect state isolation |
| `task_assignment_rule.h` | `core/app_task.cpp` | pre-assignment maintenance and OTA gate |
| `mqtt_recovery.h` | `net/mqtt_link.cpp` | offline task-event queue, reconnect flush/hello gating, retry backoff, wrap-safe elapsed/ago helpers |
