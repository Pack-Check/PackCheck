# PackCheck Cart Firmware v0.15 — Architecture & Device Guide

**Related docs:** [mqtt-contract.md](./mqtt-contract.md) · [structure.md](./structure.md) · [firmware/README.md](../firmware/README.md) · [Root README](../README.md)

## Overview

The cart firmware v0.15 is a full rewrite of the old Arduino firmware in **ESP-IDF v6.1.1**. Task handling, MQTT over TLS, BLE floor detection, signed over-the-air updates and power saving all run on the prototype cart.

The firmware runs on an ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM) mounted on a hotel luggage cart. It reads two VL53L0X distance sensors (bags on or off), an MPU6050 (motion), a MAX1704x fuel gauge and five buttons, drives a 2.8" ILI9341 display and a buzzer, and talks to the Spring Boot backend through an EMQX MQTT broker.

| Item | Value |
|---|---|
| Firmware version | 0.15.x |
| Framework | ESP-IDF v6.1.1, C++ |
| Broker | EMQX Cloud Serverless, TLS port 8883 |
| Firmware releases | github.com/Pack-Check/packcheck-firmware (signed binaries only) |
| Status | Firmware release candidate; motion wake-up still to be verified with a log; battery % pending a gauge replacement |

## Features — what is new compared with the old firmware

| Area | Old firmware (Arduino) | New firmware (ESP-IDF v0.15) |
|---|---|---|
| Code structure | Few large files | Layered modules (board, drivers, services, app, net, ui, core), one responsibility each, commented headers |
| Floor detection | Wi-Fi BSSID scan + per-hotel access point database in the backend | BLE beacons on the cart: iBeacon (Major = floor) or registered tags; sticky rule, scan only while the floor can change; floor history kept in flash |
| MQTT security | TLS without certificate check (any server trusted) | TLS with certificate verification, per-cart login provisioned over USB |
| MQTT traffic | Periodic messages | Only on change; offline queue for task events (with `ago`); Last Will for offline; retained-task guard |
| Task flow | Basic | Request page hides floor and room until ACCEPT; auto-complete from bag load and unload; refusals BUSY / NOT_READY / MAINTENANCE / UPDATING; duplicate and cancel handling |
| Occupancy | Same thresholds | Same rule, plus NOT_CALIBRATED / UNKNOWN states, no-target handling, Loaded / Unloaded events, sensor fault page |
| Motion | Sample-to-sample magnitude (4 to 6 s delay on gentle pushes) | Gravity-tracked dynamic acceleration + gyro, hysteresis: MOVING after 0.3 s, STATIONARY after 3 s |
| Calibration | Basic | Technician flow (2 s hold), stored in flash, tilt check at boot and while running |
| Firmware updates | USB only | Signed OTA over MQTT + GitHub Releases: wrong key rejected, URL allowlist, rollback, auto-retry, UPDATING screen |
| Power | Always on | Light sleep when idle, motion wake-up, distance sensors on demand, slower network tick |
| Provisioning | Hard-coded / Wi-Fi only | USB console: cart ID, broker, MQTT login; Wi-Fi setup hotspot by holding WIFI_SETUP at power-on |
| Diagnostics | Serial prints | Boot banner, heartbeat, crash dump partition, console commands (`show`, `beacon`, `floor`, `ota`, `power`) |

## Architecture

Two FreeRTOS tasks do the work: the **app task** on core 1 runs the cart, the **network task** on core 0 runs Wi-Fi, MQTT and OTA. They exchange data only through `net_bus`, so a slow network never blocks a button or a sensor.

```mermaid
flowchart LR
    subgraph Core1["Core 1"]
        APP["app task<br/>drivers · services · task logic · power"]
        UI["ui task<br/>pages · PSRAM frame buffer"]
    end
    subgraph Core0["Core 0"]
        NET["net task<br/>Wi-Fi · MQTT · OTA"]
        CON["console<br/>USB commands"]
    end
    APP -- "page model" --> UI
    APP <-- "net_bus (queues + flags)" --> NET
    CON --> NET
    SENS["VL53L0X ×2 · MPU6050 · gauge · buttons"] --> APP
    BLE["BLE floor beacons"] -.-> APP
    NET -. "TLS 8883" .-> BROKER["EMQX broker"]
    BROKER -.-> BACKEND["Spring Boot backend"]
    NET -. "HTTPS" .-> GH["GitHub Releases (signed .bin)"]
```

| Task | Core | Period | Job |
|---|---|---|---|
| app | 1 | 10 ms (1 s when IDLE) | Drivers, services, task logic, status reports, power modes |
| ui | 1 | On demand | Draws pages into a PSRAM frame buffer and sends them to the TFT |
| net | 0 | 50 ms (250 ms when IDLE) | Wi-Fi state machine, MQTT link, OTA scheduling |
| console | 0 | Blocking read | USB commands |
| heartbeat | any | 10 s (60 s when IDLE) | Uptime and memory log |

Design rules: one module per job; drivers know no business logic; `board_pins.h` is the only place with pin numbers; the app task never blocks on the network; settings and calibration live in flash and survive updates.

**Pure rules (`main/logic/`).** The decisions that can be checked without hardware live in header-only files with no ESP-IDF includes: floor rules (`floor_rule.h`), keeping the strongest beacons (`top_n.h`), occupancy per sensor (`occupancy_rule.h`), calibration baseline (`calibration_rule.h`) and the taskId limit (`task_id.h`). The services call them; the host unit tests test them.

## How the device works

The bellboy only ever presses ACCEPT; everything else (moving, loading, unloading, completing) is detected by the cart's sensors and reported to the backend.

### Start-up
1. Boot banner (version, chip, RAM); storage, cart settings and beacon list load from flash; the last known floor is restored.
2. Power management, heartbeat and BLE start, then the app task (screen logo, buttons, buzzer, sensors, calibration, occupancy, task logic) and the network task (Wi-Fi, MQTT, USB console).
3. A fresh firmware update stays on trial until it reaches the MQTT broker; otherwise the cart rolls back after 10 minutes.
4. The first status message after connecting carries `fw`, `rssi` and `up` (seconds since boot).

### Screen and buttons
- Home page: battery, floor, Wi-Fi and MQTT state. The screen turns off 30 s after the last activity; DISPLAY_WAKE turns it on.
- ACCEPT is the only bellboy button. WIFI_SETUP (held at power-on), CALIBRATION and CALIBRATION_PAGE (2 s hold) are technician-only.
- Fault pages take priority: Wi-Fi setup, sensor fault, calibration needed.

### A task from request to completion
1. **Request:** the backend publishes a task. The cart beeps and shows "Request waiting"; floor, room and type stay hidden until ACCEPT. Status `WAITING_FOR_ACCEPT`.
2. **Accepted:** the details appear. Status `WAITING`.
3. **Moving:** the cart starts moving. Status `IN_PROGRESS`.
4. **Bags on:** both distance sensors are compared with the calibrated empty cart. Status `CART_REACHED_GUEST`.
5. **Bags off:** the cart is empty and still, a completion page shows; ACCEPT completes at once, or it completes by itself after 5 s. Status `COMPLETED`, then `IDLE`.

The same flow covers check-in and check-out. Putting bags back or moving the cart inside the 5 s window cancels the completion; a long press never completes a task.

### Bags (occupancy)
- Occupied when the far sensor is 100 mm or the near sensor 70 mm closer than the calibrated empty value, held for 1.5 s.
- During a task: live, every change is sent at once. When idle: checked every 30 s, sent only when it changes.

### Motion
MOVING after 0.3 s of movement (acceleration without gravity, plus rotation), STATIONARY after 3 s of stillness. Motion rides along in every status message but never triggers one by itself.

### Floor (BLE beacons)
- A beacon per floor near the lift lobby: iBeacon with the PackCheck UUID (Major = floor) or a tag registered by MAC over USB.
- The floor changes only when another floor's beacon is close (at or above the threshold, 3+ packets in 6 s), 6 dB stronger than the current floor's beacon, and the cart moved in the last 2 minutes.
- Scanning runs only while the floor can change: while moving, for 2 minutes after a move, and for the first 2 minutes after power-on.

## Power management

When the cart has nothing to do for 5 s it goes IDLE and the CPU light-sleeps between events, while Wi-Fi and MQTT stay connected, so a task still arrives within about a second.

| Mode | When | What runs |
|---|---|---|
| ACTIVE | Task, cart moving, screen on, buzzer, button held, calibration, firmware update, Wi-Fi setup, BLE floor scan | Everything, 10 ms loop |
| IDLE | None of the above for 5 s | Loop once per second or at once on a wake-up; CPU in automatic light sleep in between |

In IDLE:
- **Wake-ups:** any button, the MPU6050 motion interrupt on GPIO 13 (wake-on-motion, about 0.1 mA), an MQTT message, the USB console.
- **Distance sensors** are off (XSHUT low). Every 30 s they switch on for about 1 s to check occupancy.
- **Motion sensor** runs in low-power wake-on-motion mode and keeps its learned gyro offset on wake-up.
- **Network task** ticks every 250 ms; the heartbeat log comes every 60 s.
- **Pins** keep their level during sleep.

Why light sleep and not deep sleep: deep sleep drops Wi-Fi and MQTT, so every wake-up would need a new TLS connection (3 to 6 s) and a task from the bell desk would wait.

Testing note: the native USB port stops in light sleep, so while it is plugged into a PC the CPU stays awake (`CONFIG_USJ_NO_AUTO_LS_ON_CONNECTION`). `power stay` / `power auto` keep the CPU awake or return to normal.

## Connectivity

All topics start with `packcheck/v1/hotel/<hotelId>/cart/<cartId>/` (falling back to `packcheck/v1/cart/<cartId>/` only if `hotel_id` is not yet provisioned in flash). QoS 1, keepalive 30 s, TLS with certificate verification. Full contract: [mqtt-contract.md](./mqtt-contract.md).

When the network is down: task events are queued (16 entries) and sent after the reconnect with `ago`; MQTT pauses while Wi-Fi is down; Wi-Fi reconnects with back-off. Retained task messages and duplicate task IDs are ignored.

## Firmware updates (OTA)

Only the team can update carts: the image must carry an RSA-3072 signature from the team's private key, the link must point at the team's release repository, and the broker ACL lets only the team account publish to `ota`.

Safety rules in the cart:
- Link must start with `https://github.com/Pack-Check/packcheck-firmware/releases/download/`.
- Starts only when the cart is idle and parked with Wi-Fi and MQTT up. New tasks during an update are refused with `UPDATING`.
- Network trouble is retried 3 times (30 s, 2 min, 5 min). A wrong signature, wrong version or missing file (HTTP 4xx) fails at once.
- The new firmware must reach MQTT within 10 minutes, otherwise the bootloader returns to the previous version.
- Before the restart the cart sends `online:false, reason:update` and disconnects cleanly.

Release procedure:
1. Raise `PROJECT_VER` in `firmware/CMakeLists.txt` and run `idf.py build`; the build signs `build/packcheck.bin` with `keys/packcheck_signing_key.pem`.
2. Create a GitHub release in `Pack-Check/packcheck-firmware`, tag `v<version>` (with the v), attach `build/packcheck.bin`.
3. Publish `{"version":"<version>","url":"https://github.com/Pack-Check/packcheck-firmware/releases/download/v<version>/packcheck.bin"}` to `packcheck/v1/hotel/<hotelId>/cart/<id>/ota`.
4. Watch `ota/state`: UPDATED with the new `fw` means done.

Signing key rules: the `.pem` never goes into git (`keys/` and `*.pem` are ignored, and CI fails if one is tracked), chat, screenshots or the cloud; it is backed up privately. CI builds with a throwaway key and never publishes that image.

## Setup, provisioning and build

```
cd firmware
idf.py build
idf.py -p COMx flash monitor
```

- ESP-IDF v6.1.1. Settings live in `sdkconfig.defaults`; after changing it, delete `sdkconfig` once.
- External components (MQTT client, cJSON) download on the first build; commit `dependencies.lock`, never `managed_components/`.

Provisioning (USB only):
1. Type `provision`: hotel ID, cart ID, broker host and port, MQTT username and password (the password is never shown again).
2. Wi-Fi: hold WIFI_SETUP while powering on; pick the hotel network on a phone via the cart's hotspot.
3. Calibration (technician): hold CALIBRATION_PAGE 2 s, empty cart in its normal position, press CALIBRATION.
4. Floor beacons: iBeacons with the PackCheck UUID need no setup; other tags `beacon add <MAC> <floor>`; set the close level with `floor threshold <dBm>` after a `floor survey` in the hotel.

| Command | What it does |
|---|---|
| `show` | Hotel ID, Cart ID, broker, firmware, Wi-Fi, MQTT, floor, update and power state |
| `provision` / `mqtt-rotate` / `clear` | Set all settings, rotate only MQTT credentials (keeps hotel, cart, broker, Wi-Fi, calibration), or erase provisioning |
| `beacon scan` / `list` / `add` / `del` | Find and register BLE tags |
| `floor watch` / `survey` / `history [clear]` / `threshold [dBm]` | Live floor signals, guided measurement, diary, close level |
| `ota <version> <url>` | Start a signed update over USB (team only) |
| `power` / `power stay` / `power auto` | Show the power mode, keep the CPU awake, back to normal |

## Test status (prototype cart)

| Area | Test on hardware | Result |
|---|---|---|
| Task flow | Request hidden until ACCEPT, auto-complete from load / unload, refusals | Passed |
| MQTT | TLS connect, Last Will (~45 s), offline queue with `ago`, retained-task guard, `up` | Passed |
| Network | Router switched off mid-download, reconnect | Passed |
| BLE floor | Switch at ~1.5 m (threshold -76 dBm), never switches while parked, scan off after 2 min, floor restored after reboot | Passed at the desk with a test beacon |
| OTA | Normal updates (0.13.0 → 0.15.x), ALREADY, outside URL refused, wrong key rejected, UPDATING refusal, retries after router outage, HTTP 404, clean goodbye, rollback trial | Passed |
| Power | IDLE entered, occupancy still reported every 30 s, button and MQTT wake-ups | Passed |
| Power | Motion wake-up on GPIO 13 | Not yet confirmed in a log |
| Power | Average current, run time per charge | Not measured (hardware fix first) |
| Battery | Percentage from the MAX17043 | Fails on the prototype; gauge replacement planned |
| Soak (host) | Automated Python soak-analyzer tests (`firmware/test/soak/test_soak_test.py`) + 72 h accelerated MQTT recovery simulation (`firmware/tools/soak_test.py simulate`) | Passed (host simulation only — not ESP32-S3 hardware) |
| Soak (hardware) | 24–72 h continuous run on ESP32-S3 with controlled broker/network interruptions | Pending hardware run (procedure, firmware diagnostics, and analyzer ready) |

## Unit tests (host)

The rules in `main/logic/` are tested on a PC (no ESP32, no ESP-IDF; CMake and a C++17 compiler):

```bash
cmake -S firmware/test/host -B firmware/test/host/build
cmake --build firmware/test/host/build
ctest --test-dir firmware/test/host/build --output-on-failure
```

CI runs them in the `firmware-tests` job. This includes `test_mqtt_recovery.cpp`, which covers offline task-event queueing, FIFO ordering under enqueue failure, retry backoff, hello delivery after reconnect, disconnect during the hello wait window, drop-oldest overflow behavior, and 32-bit millisecond wrap-around. Drivers, BLE, Wi-Fi, MQTT TLS transport and OTA need the hardware or the network and are covered by the hardware tests above.

## Long-duration soak test (24–72 h)

The firmware emits the telemetry required for a repeatable 24–72 h stability run without any extra debug build:

- **Boot banner (`sysinfo`):** firmware version, build date/time, ESP-IDF version, chip revision/cores, flash size, PSRAM size, initial free RAM/PSRAM, and last reset reason.
- **Heartbeat (`heartbeat`):** every 10 s (ACTIVE) or 60 s (IDLE) — beat count, uptime in seconds, free internal RAM, minimum free internal RAM, **largest contiguous free internal block** (`max`), free PSRAM, MQTT state, and counters `c` (connects), `d` (disconnects), `q` (queued offline events), `ef` (enqueue failures), and `dr` (oldest queued events dropped).
- **Console (`show`):** prints the same reset reason, memory stats, and MQTT counters on demand.

### Setup (hardware run)

1. Build and flash the target release firmware (record `PROJECT_VER` from `firmware/CMakeLists.txt` and git commit SHA).
2. Provision the test cart over USB (`provision` + Wi-Fi setup) pointing at a staging/test MQTT broker over TLS port 8883. **Never record passwords, tokens, or signing keys in logs or committed evidence.**
3. Use `power auto` for production-like light-sleep behavior (or document `power stay` if testing with USB always connected and note the difference).
4. Record hardware details: board revision, ESP32-S3 N16R8, attached sensors (VL53L0X x2, MPU6050, MAX1704x, ILI9341), power supply source, and ambient conditions.

### Execution & controlled interruptions

Start timestamped capture on the host PC (requires Python 3.10+; `pyserial` only needed for `--port`, otherwise pipe `idf.py monitor`):

```bash
# Option A: direct serial capture (preferred for physical hardware; marks physical_hardware=true)
python firmware/tools/soak_test.py capture \
  --port COMx --baud 115200 \
  --output-dir firmware/test-artifacts/run-001 \
  --firmware-version 0.15.3 \
  --git-commit "$(git rev-parse HEAD)" \
  --hardware "ESP32-S3 N16R8" \
  --board-revision "<board-rev>" \
  --cart-id CRT-SOAK-01 \
  --hotel-id 1 \
  --broker-host staging-broker.example \
  --power-mode auto \
  --attached-hardware "VL53L0X x2, MPU6050, MAX17048, ILI9341" \
  --environment "22C indoor bench" \
  --target-hours 24

# Option B: pipe ESP-IDF monitor output (pass --physical-hardware explicitly)
idf.py -C firmware -p COMx monitor | python firmware/tools/soak_test.py capture --input - \
  --physical-hardware \
  --output-dir firmware/test-artifacts/run-001 \
  --firmware-version 0.15.3 \
  --hardware "ESP32-S3 N16R8" \
  --board-revision "<board-rev>" \
  --cart-id CRT-SOAK-01 \
  --hotel-id 1 \
  --broker-host staging-broker.example \
  --power-mode auto \
  --attached-hardware "VL53L0X x2, MPU6050, MAX17048, ILI9341" \
  --environment "22C indoor bench" \
  --target-hours 24

# Option C: analyze an existing raw or captured log file
python firmware/tools/soak_test.py analyze --input firmware/test-artifacts/run-001/soak.log \
  --target-hours 24 \
  --strict \
  --json-out firmware/test-artifacts/run-001/summary.json \
  --md-out firmware/test-artifacts/run-001/summary.md

# Release-gate verification before closing issue #48 (also run in CI when artifacts exist)
python firmware/tools/soak_test.py verify-artifacts firmware/test-artifacts/run-001 --min-hours 24
```

During the 24–72 h run, execute this controlled interruption schedule and note UTC timestamps in `soak-artifacts/run-001/metadata.json` (`--notes`):

1. **Baseline (0–2 h):** Normal idle/active operation with at least 2 full task cycles.
2. **Broker outage (e.g., T+2 h, T+14 h, T+26 h):** Block port 8883 or restart the test broker for 2–5 minutes while Wi-Fi stays up. Verify `mqtt: DISCONNECTED`, offline task event queueing (`Offline: kept ...`), reconnect (`CONNECTED`), FIFO flush with `ago`, and hello (`fw`, `rssi`, `up`).
3. **Wi-Fi loss (e.g., T+6 h, T+18 h):** Disable/reboot the test AP for 2–5 minutes. Verify `Wi-Fi down: MQTT paused`, Wi-Fi reconnect, MQTT reconnect, and status continuity.
4. **Silent drop / outbox pressure (optional):** Drop packets at the firewall without sending TCP RST for ~60 s to confirm keepalive timeout recovery and zero lost task transitions (within the 16-entry queue).
5. **Steady-state tail (final 6–12 h):** Leave undisturbed and confirm no drift in free internal RAM, minimum free RAM, largest contiguous block, or PSRAM.

### Evidence captured

`soak_test.py capture` writes `soak.log` (UTC ISO-8601 timestamps, secrets redacted), `metadata.json` (firmware version, hardware details, broker host only, power mode, target duration, notes), `summary.json`, and `summary.md` covering:

- Uptime span and timestamps (first/last)
- Boot/reset count and reset reasons (plus any panic/watchdog/brownout markers)
- Free, minimum, and largest-block internal RAM + PSRAM (start, end, net drop, OLS slope in KB/h)
- MQTT event counts (`connects`, `disconnects`, `wifi_pauses`, `enqueue_failures`, `dropped_oldest`)
- Status continuity (`tx_messages`, `hellos`, `missing_hellos`, `offline_kept`, `offline_flushes`, `invalid_json`)

### Pass / fail criteria

| Check | Pass | Fail | Inconclusive |
|---|---|---|---|
| `no_unexpected_resets` | 1 boot, no fault reset reason, no uptime regression, no crash/WDT markers | >1 boot, any fault reset (`CRASH`, `*WATCHDOG`, `BROWNOUT`), uptime regression, or crash marker | Empty log |
| `heap_stability` | Free RAM drop ≤ 16 KB (slope ≥ -0.5 KB/h), min free RAM drop ≤ 16 KB, largest contiguous block drop ≤ 16 KB, PSRAM drop ≤ 32 KB (slope ≥ -1.0 KB/h) | Any threshold exceeded (slopes checked over ≥ 0.5 h) | < 2 heartbeat samples |
| `mqtt_recovery` | ≥ 1 broker disconnect (Wi-Fi intact) AND ≥ 1 Wi-Fi/AP outage observed, ended `CONNECTED`, `dropped_oldest == 0` | Still disconnected at end, never reconnected, or any `dropped_oldest > 0` | Missing either broker outage or Wi-Fi outage |
| `status_continuity` | Every reconnect sent a hello (`fw`, `up`), valid JSON, non-negative `ago`, no uptime regression | Invalid JSON, missing hello after reconnect, negative `ago`, or uptime regression | No MQTT TX/connect events |
| `duration_target` | Observed uptime span ≥ target hours (24 h minimum, 72 h recommended) | — | Observed uptime span < target hours |

A run is marked **PASS** only when every check passes. Short runs (< 24 h) or runs missing either outage type are reported as **INCONCLUSIVE**, never as a pass. Host simulation (`simulate`) is never accepted as hardware evidence by `verify-artifacts`.

### Host simulation & defects found

When hardware is unavailable, you can run the stdlib-only host simulation and analyzer unit tests:

```bash
python firmware/tools/soak_test.py simulate --hours 72
python -m unittest firmware/test/soak/test_soak_test.py -v
```

During the soak-readiness code audit of `firmware/main/net/mqtt_link.cpp`, three recovery defects were found and fixed via `firmware/main/logic/mqtt_recovery.h`:

1. `queue_flush()` previously popped and discarded queued offline task events even when `esp_mqtt_client_enqueue()` returned `< 0`. It now stops on failure, keeps FIFO order, and retries after `RETRY_MS` (1 s).
2. Live task events that failed `esp_mqtt_client_enqueue()` (e.g., silent broker loss before `MQTT_EVENT_DISCONNECTED`) were dropped instead of queued. Failed live task events are now pushed into the offline queue, and new task events wait behind them to preserve order.
3. The post-connect hello (`fw`, `rssi`, `up`) cleared `s_hello_pending` even if enqueue failed. It now retries after `RETRY_MS` until accepted.

No physical 24–72 h ESP32-S3 hardware run has been executed in this repository yet; archive real hardware artifacts (`summary.md`, `summary.json`, `metadata.json`, redacted `soak.log`) once the prototype power supply is ready.

## Production hardware security requirements

The current `firmware/sdkconfig.defaults` is a prototype profile: it checks the firmware's OTA signature in software but does **not** enable hardware Secure Boot, flash encryption, or NVS encryption. MQTT credentials are stored in the ESP32-S3 NVS namespace `"cart"`, so a prototype image/board is not approved for hotel deployment.

The production ESP32-S3 build and partition table must enable all of the following (for the project's pinned ESP-IDF v6.1.1; verify the generated `sdkconfig` and partition table on the exact toolchain). Replace the prototype's `*_NO_SECURE_BOOT` software-only selections with the hardware Secure Boot selections:

```ini
CONFIG_SECURE_FLASH_ENC_ENABLED=y
CONFIG_SECURE_FLASH_ENCRYPTION_MODE_RELEASE=y
CONFIG_SECURE_BOOT=y
CONFIG_SECURE_BOOT_V2_ENABLED=y
CONFIG_SECURE_BOOT_V2_RSA_ENABLED=y
CONFIG_SECURE_BOOT_BUILD_SIGNED_BINARIES=y
CONFIG_SECURE_SIGNED_APPS=y
CONFIG_SECURE_SIGNED_ON_BOOT=y
CONFIG_SECURE_SIGNED_ON_UPDATE=y
CONFIG_NVS_ENCRYPTION=y
CONFIG_NVS_SEC_KEY_PROTECT_USING_FLASH_ENC=y
```

The production partition table must include an encrypted `nvs` partition and an encrypted `nvs_keys` (`data,nvs_keys`) partition of at least 4 KiB, sized and placed according to the ESP-IDF v6.1.1 NVS-encryption requirements. With NVS encryption enabled, `nvs_flash_init()` can generate keys on-device and store them in an empty `nvs_keys` partition; if using an explicit secure-init flow, provision keys with ESP-IDF's supported APIs. Boot must fail closed if key material or encrypted-NVS initialization fails; it must never fall back to plaintext NVS. Verify that cart settings, including MQTT username/password, are unreadable from a raw flash image.

**Provisioning is a one-time security operation.** On each production device, install the Secure Boot V2 verification-key digest and enable Secure Boot and flash-encryption eFuses using Espressif's production/release-mode provisioning flow. These eFuse changes are irreversible. Generate/provision NVS encryption keys through the supported ESP-IDF flow and protect the `nvs_keys` partition with flash encryption. Enter the independently provisioned per-cart MQTT credentials only after encrypted NVS is active. Perform the process on a sacrificial board first and keep production signing/encryption material in controlled offline or manufacturing systems, never in the repository or ordinary firmware artifacts.

After eFuses are enabled, only correctly signed production bootloader/application images and the approved encrypted-flash/update process may be used. Do not use prototype flashing, erase, recovery, or OTA procedures on production units unless they preserve the security configuration and encrypted NVS keys. Retain the existing signed-OTA application check as a separate defense; it does not replace Secure Boot.

References: [ESP-IDF v6.1.1 flash encryption](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32s3/security/flash-encryption.html), [Secure Boot V2](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32s3/security/secure-boot-v2.html), and [NVS encryption](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32s3/api-reference/storage/nvs_encryption.html).

## Known limitations and next steps

| # | Item | Type | Next step |
|---|---|---|---|
| 1 | Motion wake-up not verified in a log | Firmware | Push the idle cart, look for `ACTIVE (cart moved)` |
| 2 | Prototype supply problem; on-board regulator and USB-serial chip damaged | Hardware | New ESP32-S3 board + 3.3 V regulator on the 3V3 pin |
| 3 | Battery percentage missing (`battery: -1`) | Hardware | Replace the MAX17043 with a MAX17048 |
| 4 | Run time per charge unknown | Measurement | Measure ACTIVE / IDLE current after item 2 |
| 5 | Floor threshold and beacons only desk-tested | Field | HCBB22 beacons, `floor survey` and lift rides in the hotel |
| 6 | Per-cart identity scheme (`cart-h<hotelId>-<cartId>`), ACL generator/tests, dedicated-credential enforcement & `mqtt-rotate` added; broker deployment pending | Security | Provision a unique broker identity and password for every cart, and apply generated ACLs (see [mqtt-security.md](./mqtt-security.md)) |
| 7 | Secure Boot, flash encryption, and NVS encryption are not enabled in the prototype profile | Security | Production blocker: build and provision the ESP32-S3 with Secure Boot V2, release-mode flash encryption, encrypted NVS/`nvs_keys`, then verify raw-flash credential protection before hotel deployment |
| 8 | 24–72 h physical hardware soak run pending (procedure, diagnostics, MQTT recovery fixes, and automated harness ready) | Test | Run `soak_test.py capture` on a provisioned ESP32-S3 for 24–72 h after item 2 and archive `summary.md` |
| 9 | Backend side of the new contract not built | Backend | See the checklist in [mqtt-contract.md](./mqtt-contract.md) |
| 10 | Production PCB | Hardware | Native USB only, 3.3 V regulator for 600 mA+ peaks, bulk capacitance |
