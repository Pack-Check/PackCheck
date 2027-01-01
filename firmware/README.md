# PackCheck cart firmware (ESP-IDF v6.1)

Architecture, features and device behaviour: [documentation/firmware.md](../documentation/firmware.md).
MQTT contract: [documentation/mqtt-contract.md](../documentation/mqtt-contract.md).

Build, flash and watch the log (in the ESP-IDF Terminal):

    idf.py -p COM7 flash monitor

Close the monitor with Ctrl+]. After editing sdkconfig.defaults or
partitions.csv run `idf.py fullclean` first.

The checked-in configuration is for prototype development, not hotel deployment:
it does not enable hardware Secure Boot, flash encryption, or NVS encryption.
Production devices must meet the security gate in
[documentation/firmware.md](../documentation/firmware.md).

Layout:

    main/board     pin map (board_pins.h is the only file with GPIO numbers)
    main/core      startup, app task (10 ms loop), power (light sleep), diagnostics
    main/drivers   hardware: buttons, buzzer, I2C, MPU6050, VL53L0X,
                   fuel gauge, ILI9341 TFT
    main/services  motion, battery, TOF filtering, calibration, occupancy,
                   BLE scan, beacons, floor detection, floor history
    main/app       task state machine (bellboy jobs)
    main/net       Wi-Fi + setup portal, MQTT, OTA, USB console, net_bus
    main/ui        screen pages, drawing, display power (own UI task)
    tools/         gen_fonts.py (regenerates main/ui/fonts, rarely needed)

The build needs the signing key at `keys/packcheck_signing_key.pem`
(never committed, see "Firmware updates" below).

## Provisioning a cart (once, over USB)

In the serial monitor (`idf.py -p COMx monitor`) type:

    provision

and answer: hotel ID, cart ID, broker host, broker port (8883), MQTT username,
MQTT password. Enter keeps the current value, Ctrl+C cancels.
`show` prints the settings (password hidden), `clear` erases them.
Stored in flash; survives firmware and OTA updates. (Carts upgraded over OTA without
a stored hotel ID or matching per-cart credentials fail closed and cannot connect until provisioned.)

## MQTT messages (backend contract)

Topics (`<hotelId>` = numeric hotel ID, `<id>` = cart ID):

| Topic | Direction | Payload |
|---|---|---|
| `packcheck/v1/hotel/<hotelId>/cart/<id>/task`   | backend -> cart | `{"requestedFloor":4,"requestedRoom":"412","taskType":"Check-out","taskId":"T-1042"}` or `{"action":"cancel","taskId":"T-1042"}` |
| `packcheck/v1/hotel/<hotelId>/cart/<id>/mode`   | backend -> cart (publish RETAINED) | `{"mode":"MAINTENANCE"}` / `{"mode":"ACTIVE"}` |
| `packcheck/v1/hotel/<hotelId>/cart/<id>/status` | cart -> backend | `{"taskStatus":"IN_PROGRESS","taskId":"T-1042","occupancy":"OCCUPIED","motion":"MOVING","floor":3,"battery":-1,"fault":"NONE"}` |
| `packcheck/v1/hotel/<hotelId>/cart/<id>/online` | cart/broker -> backend | `{"online":true}` on connect, `{"online":false}` from the broker (Last Will) ~45 s after the cart vanishes. Retained. |

Status is sent only when something changes. Extra fields: `refused`
(BUSY / NOT_READY / MAINTENANCE, once, after a refused request) and
`fw` + `rssi` (first status after each connect). When `fault` is not
NONE, ignore `occupancy`. `floor` / `battery` = -1 means unknown.
`motion` (MOVING / STATIONARY) is the state at send time; a motion change alone
does not send a message.

Hello (first status after each connect) adds `fw`, `rssi`, `up` (seconds
since boot; `up` smaller than a task's age = the cart rebooted and lost it).
Task events that happen while offline are queued (16, RAM) and sent after
the reconnect with `ago` (seconds since the event). Tasks must never be
published with Retain: the cart ignores retained task messages.

Occupancy timing: during a task every change is sent at once; while
idle it is checked every 30 s and sent only if it changed. The first
status after a connect waits 1.5 s so a retained mode is applied first.

## Floor detection (BLE beacons)

One beacon per floor in the lift lobby (more on big floors). Two kinds:

| Beacon | How the cart gets the floor | Setup |
|---|---|---|
| iBeacon, UUID `EC67503A-6AF9-46E5-9375-3F487B740A7F` | floor = Major | Program UUID / Major = floor / Minor = beacon no. |
| Fixed beacon without iBeacon (IndieSemic ISC-Beacon-V01) | MAC address -> floor list | `beacon add <MAC> <floor>` over USB |

The floor changes only when another floor's beacon is close (smoothed signal
>= threshold, default -65 dBm, 3+ packets in 6 s), stronger than the current
floor's beacon by 6 dB, and the cart moved in the last 2 minutes. Otherwise it
stays (signals through a slab never reach the threshold). The last floor is
kept in flash across reboots.

BLE listens only while the floor can change (cart moved in the last 2 min, or
floor unknown); a parked cart has its BLE scan off.

Console: `beacon scan`, `beacon list`, `beacon add/del`, `floor watch`,
`floor survey`, `floor history [clear]`, `floor threshold [dBm]`.

## Firmware updates (OTA)

Team only. Two locks: the broker ACL (only the team/backend account may
publish to `.../ota`) and signed images (the cart refuses any image not
signed with `keys/packcheck_signing_key.pem`).

| Topic | Direction | Retain | Payload |
|---|---|---|---|
| `packcheck/v1/hotel/<hotelId>/cart/<id>/ota` | team -> cart | allowed | `{"version":"0.14.1","url":"https://github.com/Pack-Check/packcheck-firmware/releases/download/v0.14.1/packcheck.bin"}` |
| `packcheck/v1/hotel/<hotelId>/cart/<id>/ota/state` | cart -> team | yes | `{"state":"DOWNLOADING","version":"0.14.1","fw":"0.14.0","progress":50}` |

States: WAITING (until idle and parked), DOWNLOADING (0/25/50/75 %),
REBOOTING, FAILED (+reason), ALREADY, then UPDATED or ROLLED_BACK after the
restart. During an update new tasks are refused with `"refused":"UPDATING"`.
New firmware must reach MQTT within 10 minutes or the cart rolls back.

Network trouble (no answer, download cut off) is retried 3 times, after
30 s, 2 min and 5 min; meanwhile the state is WAITING with
`"retry":n,"retryInSec":s,"reason":"..."` and the cart works normally.
A wrong signature, wrong version or missing file fails at once.
Downloads use IPv4 only; the log names each server contacted
(`connected to ...`, `redirected to ...`, DNS result on failure).

Before the update restart the cart publishes
`{"online":false,"reason":"update"}` (retained) on `.../online` and
disconnects cleanly, so the backend knows at once that the cart is
restarting for an update (back within ~15 s with `{"online":true}`).

The allowed link prefix is in `main/net/ota_config.h`.

### One-time setup
1. `mkdir keys` and
   `espsecure generate-signing-key --version 2 --scheme rsa3072 keys/packcheck_signing_key.pem`
2. Back the key up somewhere safe and private. Never commit it (git ignores
   `keys/` and `*.pem`). Lost key = carts can no longer be updated over the
   air; leaked key = anyone can update them.
3. Flash the first signed firmware over USB.

### Releasing a version
1. Bump `PROJECT_VER` in `CMakeLists.txt`, build (`idf.py build`).
2. Upload `build/packcheck.bin` (the signed one) to a GitHub release tagged
   `v<version>` in the public firmware repository.
3. Publish to `packcheck/v1/hotel/<hotelId>/cart/<id>/ota` (or type `ota <version> <url>`
   over USB) and watch `.../ota/state`.

## Power saving

Two modes, decided by the app every loop:

| Mode | When | What runs |
|---|---|---|
| ACTIVE | task, moving, screen on, buzzer, button held, calibration, firmware update, Wi-Fi setup, BLE floor scan (2 min after moving) | everything, 10 ms loop |
| IDLE | none of the above for 5 s | CPU in automatic light sleep between events; loop once per second |

In IDLE:
- Wi-Fi and MQTT stay connected (Wi-Fi modem sleep); a task request wakes the cart at once.
- MPU6050 in wake-on-motion mode (~0.1 mA); its INT pin (GPIO 13) wakes the CPU when the cart is moved.
- Buttons wake the CPU (GPIO wake-up).
- Distance sensors are OFF (XSHUT low). Every 30 s they are switched on for about 1 s to
  check occupancy; a change is confirmed with the normal 1.5 s rule and sent.
- During a task the distance sensors stay on (live occupancy).
- Heartbeat log every 60 s instead of 10 s.
- USB console: the first characters wake the CPU and are lost. Press Enter once, then type.
  `power stay` keeps the CPU awake for testing, `power auto` returns to normal, `show` prints the mode.

Hardware: MPU6050 INT must be wired to GPIO 13 (not 21: next to the USB pins on this board). Settings are in `sdkconfig.defaults`
(power management block): after pulling this version, delete `sdkconfig` once so they apply.

## External components

`main/idf_component.yml` pulls the MQTT client and cJSON from the
Espressif component registry on the first build (internet needed
once). Commit `dependencies.lock`; do not commit `managed_components/`.
