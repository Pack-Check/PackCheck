# PackCheck MQTT contract (firmware v0.15)

Contract between the cart firmware (`firmware/`) and the backend. Architecture and device behaviour: [firmware.md](./firmware.md). Per-cart identities, broker ACLs, rotation, and revocation: [mqtt-security.md](./mqtt-security.md).

Broker: EMQX Cloud Serverless (TLS, port 8883). One login per cart for production.
Cart ID example: `CRT012026`. All topics: `packcheck/v1/cart/<cartId>/...`

Cart IDs are unique across all hotels. The hotel is not in the topic: the backend looks it up from the registered cart.

> **Do not set a Hotel ID on a cart.** Firmware built from `main` needs one to connect and then uses `packcheck/v1/hotel/<hotelId>/cart/<cartId>/...`, which the backend does not listen to. Keep carts on 0.15.4 until a separate firmware change removes the Hotel ID.

## Topics

| Topic | Direction | Retain | Payload |
|---|---|---|---|
| `.../task` | backend -> cart | **NEVER** | New task: `{"requestedFloor":2,"requestedRoom":"215","taskType":"CHECK_IN","taskId":"T-10"}` · Cancel: `{"action":"cancel","taskId":"T-10"}` |
| `.../mode` | backend -> cart | **YES** | `{"mode":"ACTIVE"}` or `{"mode":"MAINTENANCE"}` |
| `.../status` | cart -> backend | no | `{"taskStatus":"IDLE","taskId":"T-10","occupancy":"EMPTY","motion":"STATIONARY","floor":2,"battery":-1,"fault":"NONE"}` |
| `.../online` | cart / broker -> backend | YES | `{"online":true}` on connect; `{"online":false,"reason":"update"}` from the cart just before an update restart; `{"online":false}` from the broker (Last Will) ~45 s after the cart vanishes |
| `.../ota` | team only -> cart | allowed | `{"version":"0.15.1","url":"https://github.com/Pack-Check/packcheck-firmware/releases/download/v0.15.1/packcheck.bin"}` |
| `.../ota/state` | cart -> team | YES | `{"state":"DOWNLOADING","version":"0.15.1","fw":"0.15.0","progress":50}` (+`reason` on FAILED, +`retry`/`retryInSec`/`reason` while retrying) |

QoS 1 everywhere. Keepalive 30 s. `taskId` is optional for the cart but needed for cancel, duplicate detection and the ack/resend rule below. **`taskId` is at most 39 characters** (a UUID is 36). A task or cancel with a longer `taskId` is ignored by the cart (logged), never shortened: a shortened ID would come back in `status` as a different ID.

**Changed from the Arduino firmware:** the cart detects its floor itself (BLE) and sends `floor` in `status`. It no longer sends `bssids[]` and ignores `.../floor`.

## Status fields
- `taskStatus`: IDLE, WAITING_FOR_ACCEPT, WAITING, IN_PROGRESS (cart moving), CART_REACHED_GUEST (bags on), COMPLETED
- `taskId`: present while a task is active
- `occupancy`: OCCUPIED / EMPTY (ignore when `fault` != NONE)
- `motion`: MOVING / STATIONARY, state at send time. A motion change alone does NOT send a message (cost), so between messages the frontend shows the last known value.
- `floor`: from BLE beacons; -1 = unknown. Sent immediately when it changes.
- `battery`: % in 5 % steps, -1 = unknown
- `fault`: NONE, SENSOR, CALIBRATION, MAINTENANCE
- `refused`: BUSY / NOT_READY / MAINTENANCE / UPDATING, sent once after a refused task
- Hello (first status after each connect) adds `fw`, `rssi`, `up` (seconds since boot)
- Events queued while offline arrive after reconnect with `ago` (seconds since the event)

## When status is sent
- Only on change (no periodic messages): task status/ID, occupancy, floor, battery step, fault, refusal.
- During a task: every change at once.
- Idle: occupancy checked every 30 s, sent only if changed.
- First status after connect waits 1.5 s so the retained mode is applied first.

## Firmware updates (OTA)
- Team only: broker ACL (only the team/backend account may publish `.../ota`) + images signed with the team's private key (cart refuses anything else). Link must start with `https://github.com/Pack-Check/packcheck-firmware/releases/download/`.
- `ota/state` values: WAITING (until idle + parked), DOWNLOADING (0/25/50/75 %), REBOOTING, FAILED (+reason), ALREADY, then UPDATED or ROLLED_BACK after the restart.
- While an update is active (WAITING / DOWNLOADING / REBOOTING), `ota/state` always shows that update: a second request that is refused (e.g. "an update is already running", bad URL) or would answer ALREADY is only logged on the cart, not published. A new valid request while WAITING replaces the waiting one (WAITING for the new version).
- Network trouble is retried 3 times (after 30 s, 2 min, 5 min): state WAITING with `"retry":1..3,"retryInSec":30|120|300,"reason":"no answer from <host>"`. The cart works normally while waiting. After the 3rd retry: FAILED with `(after 3 retries)`. Wrong signature / wrong version / missing file (HTTP 4xx): FAILED at once.
- Starts only when the cart has no task, is parked and not calibrating. Moving the cart during the download does not stop it. New tasks during an update are refused with `UPDATING`.
- Restart: after REBOOTING the cart publishes `{"online":false,"reason":"update"}` and disconnects cleanly; it is back within ~15 s with `{"online":true}` and `ota/state` UPDATED.
- New firmware must reach MQTT within 10 minutes, otherwise the cart restarts on the previous firmware (rollback).

## Floor detection (cart side, BLE)
- Beacons: iBeacon UUID `EC67503A-6AF9-46E5-9375-3F487B740A7F`, Major = floor, Minor = beacon no. Fixed tags registered by MAC over USB (`beacon add <MAC> <floor>`).
- Floor changes only when another floor's beacon is close (>= threshold, 3+ packets in 6 s), 6 dB stronger than the current floor's beacon, and the cart moved in the last 2 min. Parked cart: BLE scan off, floor cannot change.
- Final threshold is set in the hotel with `floor survey`.

## Cart behaviour
- Duplicate taskId for the current task: ignored.
- Cancel with a taskId that is not the current task: ignored.
- Retained task messages: ignored **only when the broker replays them at subscribe time**. Under MQTT 3.1.1 a retained task published while the cart is already subscribed arrives without the retain flag, so the cart treats it as a normal task (and ignores it after the next reconnect). The cart cannot detect this case: the broker must block it (see the broker checklist).
- Task details (floor/room/type) are hidden on the cart screen until the bellboy presses ACCEPT.

## Broker checklist (EMQX)
- [ ] Only the backend account may publish `packcheck/v1/cart/+/task` (deny everyone else)
- [ ] Refuse retained publishes on `packcheck/v1/cart/+/task` where the broker supports it (EMQX 5.1+ rule: action publish, retain true, permission deny). If the EMQX Cloud console offers no Retain option, this rests on the backend never setting Retain on tasks (backend checklist), so keep that covered by a backend test
- [ ] ACL: only the team/backend account may publish `packcheck/v1/cart/+/ota`

## Backend checklist (Spring Boot)
- [x] Subscribe `packcheck/v1/cart/+/status`, `packcheck/v1/cart/+/online`, `packcheck/v1/cart/+/ota/state`
- [x] Keep the MQTT session for 1 h (clean start off), so messages sent during a short backend restart are not lost
- [x] Publish `/mode` with Retain. On a cart's first status after a connect, send the registered mode again if the cart reports another one (only when `fault` is NONE or MAINTENANCE: SENSOR and CALIBRATION hide the mode)
- [x] In a refusal, `taskId` is the rejected task: do not store it as the active task
- [x] `updating` = live `ota/state` DOWNLOADING or REBOOTING; ignore retained replays; cleared when the cart connects
- [x] Take `floor` from `status` (stop resolving it from `bssids`; stop publishing `.../floor`)
- [x] Send a `taskId` with every task (max 39 characters)
- [x] Never publish to `/task` with Retain
- [x] Task ack: the request is saved as SENT; if the cart does not answer within 10 s, the backend sends a cancel and the request fails (NO_ANSWER)
- [x] `IDLE` without `COMPLETED` for 15 s while a request is active: the task is lost (for example the cart restarted), the request fails (TASK_LOST)
- [x] A cart that reports a task whose request has already ended gets the cancel again
- [ ] `online:false`: mark cart unavailable, reassign its pending tasks. With `"reason":"update"`: show "updating", expect `online:true` within ~1 min
- [ ] `up` smaller than the task's age: cart rebooted, task lost -> reassign
- [x] Message with `ago`: event time = receive time - ago
- [x] Stuck in `WAITING_FOR_ACCEPT` for 1 minute: send cancel, the request fails (NOT_ACCEPTED)
- [ ] After a failed request: offer it to the next nearest cart
- [ ] `refused` (any value): offer the task to the next nearest cart
- [x] Treat status as "latest state wins" (duplicates are harmless)
- [ ] Nearest-cart selection: online && IDLE && fault NONE && EMPTY && battery OK && not updating, nearest `floor`
- [ ] Frontend: `motion` is a snapshot from the last message, not live
- [ ] OTA only from a team/admin account; never expose the `ota` topic to hotel staff accounts
- [ ] Before hotel deployment: per-cart logins + ACL (cart may publish only `status`/`online`/`ota/state`, subscribe only to its own `task`/`mode`/`ota`; never `ota` publish); every cart and backend instance uses independently provisioned credentials in all environments; remove any shared test login
