# PackCheck MQTT Identities, ACLs & Credential Lifecycle

**Related docs:** [mqtt-contract.md](./mqtt-contract.md) · [firmware.md](./firmware.md) · [mqtt_acl.py](../firmware/tools/mqtt_acl.py)

This document defines the production MQTT identity model, deny-by-default broker ACL policy, provisioning workflow, credential rotation, revocation, and acceptance verification for `packcheck/v1/hotel/<hotelId>/cart/<cartId>/...`.

> **Secrets rule:** Never commit passwords, tokens, API keys, `.env` files, or firmware signing keys (`keys/`, `*.pem`) to git, PRs, issues, or captured logs.

## Deterministic Identity Naming

All production identities are case-sensitive and scoped so carts cannot collide across hotels even when two hotels reuse the same `cartId`.

| Role | MQTT Username | MQTT Client ID | Notes |
|---|---|---|---|
| Cart | `cart-h<hotelId>-<cartId>` | `h<hotelId>-<cartId>` | Unique per `(hotelId, cartId)`. Enforced by firmware (`logic/mqtt_topics.h`, `cart_config`, `mqtt_link`). Max length 57 chars. |
| Backend | `packcheck-backend` | `packcheck-backend` (or unique per instance) | Independently provisioned backend identity configured via `MQTT_USERNAME` / `MQTT_PASSWORD` / `MQTT_CLIENT_ID`. Backend rejects missing credentials, blank identities, shared/dev usernames, and `cart-*` usernames at startup. |
| Team OTA publisher | `packcheck-ota` | `packcheck-ota-<operator>` | Dedicated least-privilege identity for publishing signed OTA commands. Never shared with carts or hotel staff accounts. |

Legacy un-namespaced topics (`packcheck/v1/cart/<cartId>/...`) and shared/generic logins are **denied** in production ACLs.

## Broker ACL Matrix (Deny-by-Default)

Rules are evaluated top-to-bottom (first match wins):

| Priority | Identity | Action | Topic | Retain | Decision |
|---|---|---|---|---|---|
| 1 | `all` | `publish` | `packcheck/v1/hotel/+/cart/+/task`, `packcheck/v1/cart/+/task` | `true` | **DENY** (EMQX 5.1+ rule) |
| 2 | `all` | `all` | `packcheck/v1/cart/#` | any | **DENY** (legacy disabled) |
| 3 | `packcheck-backend` | `subscribe` | `packcheck/v1/hotel/+/cart/+/status`, `.../online`, `.../ota/state` | any | **ALLOW** |
| 4 | `packcheck-backend` | `publish` | `packcheck/v1/hotel/+/cart/+/task` (non-retained only), `.../mode`, `.../floor` | `false` for `task` | **ALLOW** |
| 5 | `packcheck-backend` | `all` | `#` | any | **DENY** (cannot publish `ota`) |
| 6 | `packcheck-ota` | `publish` | `packcheck/v1/hotel/+/cart/+/ota` | any | **ALLOW** |
| 7 | `packcheck-ota` | `subscribe` | `packcheck/v1/hotel/+/cart/+/ota/state`, `.../online` | any | **ALLOW** |
| 8 | `packcheck-ota` | `all` | `#` | any | **DENY** |
| 9 | `cart-h<H>-<C>` | `publish` | exact `packcheck/v1/hotel/<H>/cart/<C>/status`, `.../online`, `.../ota/state` | any | **ALLOW** |
| 10 | `cart-h<H>-<C>` | `subscribe` | exact `packcheck/v1/hotel/<H>/cart/<C>/task`, `.../mode`, `.../ota` | any | **ALLOW** |
| 11 | `cart-h<H>-<C>` | `all` | `#` | any | **DENY** |
| 12 | `all` | `all` | `#` | any | **DENY** (default deny) |

> **Retained `task` publishes:** Mosquitto's plain `acl_file` cannot filter on the MQTT `retain` flag alone. Production must enforce this on **EMQX 5.1+** (see generated `emqx-acl.conf` / `emqx-rules.json`) or a broker auth plugin. On the application side, `MqttService.publishTaskRequest()` always sets `retained = false` (covered by unit test).
>
> **Cart `ota` subscribe note:** Per [mqtt-contract.md](./mqtt-contract.md) and `firmware/main/net/mqtt_link.cpp`, each cart subscribes to its own exact `.../ota` topic (in addition to `.../task` and `.../mode`) to receive signed OTA update notifications. Carts are strictly **denied** from **publishing** to `.../ota`.

## Generating Broker ACL Artifacts

Keep a non-secret inventory JSON (containing only `hotelId`, `cartId`, and optional `"revoked": true`):

```json
[
  { "hotelId": "1", "cartId": "CRT-01" },
  { "hotelId": "1", "cartId": "CRT-02" },
  { "hotelId": "2", "cartId": "CRT-01" }
]
```

Generate EMQX 5.x `acl.conf`, EMQX JSON rules, and Mosquitto `acl_file` (example template: [emqx-acl.example.conf](./mqtt-acl/emqx-acl.example.conf)):

```bash
python firmware/tools/mqtt_acl.py generate --inventory carts.json --output-dir out/mqtt-acl
```

## Provisioning a Cart

1. Generate a unique random password (≥ 12 characters; 24+ random characters recommended) in your secret manager.
2. Create the broker user `cart-h<hotelId>-<cartId>` with that password in EMQX Authentication.
3. Add `{ "hotelId": "<hotelId>", "cartId": "<cartId>" }` to the inventory, regenerate ACLs with `mqtt_acl.py generate`, and apply them to the broker.
4. Over USB serial (`idf.py -p COMx monitor`), run `provision`:
   - Enter `Hotel ID`, `Cart ID`, `Broker host`, `Broker port` (`8883`), `MQTT username` (firmware prompts and enforces `cart-h<hotelId>-<cartId>`), and `MQTT password` (masked with `*`, never logged).
5. Run `show` and confirm `ClientID`, `Username`, `Password : (set)`, and `MQTT : CONNECTED`.

## Credential Storage

- **Cart firmware:** Stored per device in ESP32-S3 NVS namespace `"cart"` (survives OTA updates). Never hard-coded in firmware source or logged to serial.
- **Backend:** Loaded exclusively from environment variables (`MQTT_USERNAME`, `MQTT_PASSWORD`, `MQTT_CLIENT_ID`, `MQTT_BROKER`, `MQTT_PORT`). Missing/blank credentials or shared/dev usernames are rejected at startup on every broker and in every environment. Use a dedicated test identity for local development and tests; there is no shared-credential fallback or enable flag. Keep `MQTT_LEGACY_TOPICS_ENABLED=false` in production.
- **Cart identities:** Each cart must be provisioned with its exact `cart-h<hotelId>-<cartId>` username and an independently generated password. Firmware refuses missing/short credentials and mismatched/shared usernames; it never substitutes a shared credential.
- **Team OTA:** Stored in the release operator's secret manager only; never stored on carts or hotel staff workstations.

## Credential Rotation (Without Overwriting Unrelated Config)

1. Generate a new unique random password (≥ 12 characters) for `cart-h<hotelId>-<cartId>`.
2. Update the password for that **single** broker account (`cart-h<hotelId>-<cartId>`). Other carts and backend/OTA accounts remain untouched.
3. On the cart's USB console, run:
   ```text
   mqtt-rotate
   ```
   This updates **only** the MQTT password (and username on legacy un-scoped carts) in NVS namespace `"cart"`, bumps the config generation so `mqtt_link` reconnects cleanly, and **preserves** `hotel_id`, `cart_id`, broker host/port, Wi-Fi credentials, calibration, and BLE beacon registrations.
4. Verify with `show` that `MQTT : CONNECTED` and run a test status update on `packcheck/v1/hotel/<hotelId>/cart/<cartId>/status`.

## Credential Revocation

Use this immediately when a cart is lost, decommissioned, or suspected compromised:

1. Disable or delete **only** `cart-h<hotelId>-<cartId>` in EMQX Authentication and terminate its active client session (`h<hotelId>-<cartId>`).
2. Set `"revoked": true` for that cart in the inventory, regenerate ACLs with `mqtt_acl.py generate`, and apply to the broker. Unrelated carts continue operating without interruption.
3. Confirm the revoked credential is denied connection/publish/subscribe using the live broker acceptance script below.
4. If the physical unit is recovered, run `clear` over USB (or re-provision with a brand-new password via `provision` after re-enabling the identity).

## Automated Policy Verification & Live Broker Acceptance Checklist

Run the automated positive and negative ACL policy tests locally (no broker required):

```bash
python -m unittest firmware/test/mqtt_acl/test_mqtt_acl.py -v
python firmware/tools/mqtt_acl.py verify
```

Before production cutover, execute the secret-free live broker checklist against your staging/production EMQX 5.1+ broker (supply credentials via environment variables only):

```bash
python firmware/tools/mqtt_acl.py checklist > /tmp/verify-mqtt-acl.sh
chmod +x /tmp/verify-mqtt-acl.sh
# Export MQTT_BROKER, CART_A_USER/PASS/CLIENT, CART_B_*, REVOKED_*, BACKEND_USER/PASS, OTA_USER/PASS
/tmp/verify-mqtt-acl.sh
```

Archive the pass output (with **no passwords or tokens**) in the release/deployment ticket.

## Production Deployment Checklist

- [ ] Shared test login removed from broker Authentication.
- [ ] Every active cart provisioned with unique `cart-h<hotelId>-<cartId>` credential and `h<hotelId>-<cartId>` client ID.
- [ ] No shared-credential fallback or `MQTT_ALLOW_SHARED_CREDENTIALS` setting exists; backend and each cart use dedicated, independently provisioned credentials in all environments.
- [ ] `MQTT_LEGACY_TOPICS_ENABLED=false` in backend production environment.
- [ ] Backend uses `packcheck-backend` (not a `cart-*` account) and subscribes to `+/status`, `+/online`, and `+/ota/state`.
- [ ] `packcheck-ota` is the sole account permitted to publish `.../ota`.
- [ ] Broker rule denies retained publishes on `.../task` for all accounts (EMQX 5.1+).
- [ ] `mqtt_acl.py verify` and live broker checklist passed against the target broker.
- [ ] Rotation (`mqtt-rotate`) and revocation tested on one staging cart without disturbing unrelated carts.
