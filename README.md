# PackCheck

**Smart hotel luggage-cart management system** — ESP32 firmware + Spring Boot backend + Next.js frontend.

---

## Project Structure

```
Pack Check/
├── .gitignore       ← Root Git ignore rules
├── backend/         ← Spring Boot REST API (Java 17 / Maven)
├── documentation/   ← Product requirements, specs, changelog, and architecture docs
├── firmware/        ← ESP32-S3 cart firmware (ESP-IDF v6.1, C++)
├── frontend/        ← Next.js 16 web dashboard (TypeScript)
└── README.md
```

See [documentation/README.md](documentation/README.md) for the complete documentation index and reading guide.

See [SECURITY.md](SECURITY.md) for vulnerability reporting and
[documentation/github-policies.md](documentation/github-policies.md) for the
review and collaboration policies for this repository.

---

## Quick Start

### 1 — Backend (Spring Boot)

**Prerequisites:** Java 17, Maven

```powershell
cd backend
```

Create a `.env` file or set these environment variables before running:

| Variable | Example | Description |
|---|---|---|
| `DB_URL` | `jdbc:postgresql://localhost:5432/packcheck` | PostgreSQL JDBC URL |
| `DB_USERNAME` | `postgres` | DB user |
| `DB_PASSWORD` | `secret` | DB password |
| `JWT_SECRET` | `<64-char hex>` | JWT signing key |
| `JWT_EXPIRATION` | `86400000` | Token TTL (ms) — default 24 h |
| `MQTT_BROKER` | `<broker-host>` | MQTT broker hostname (EMQX) |
| `MQTT_USERNAME` | `<backend-user>` | MQTT user |
| `MQTT_PASSWORD` | `<secret>` | MQTT password |
| `GOOGLE_CLIENT_ID` | `...apps.googleusercontent.com` | OAuth2 Google client ID |
| `GOOGLE_CLIENT_SECRET` | `GOCSPX-...` | OAuth2 Google client secret |
| `FIREBASE_DATABASE_URL` | `https://packcheck-3268f-default-rtdb...` | Firebase RTDB URL |
| `FIREBASE_CREDENTIALS_PATH` | `./firebase-service-account.json` | Path to service account JSON |
| `FRONTEND_URL` | `http://localhost:3000` | Used for CORS allow-list |

**Run locally:**

```powershell
./mvnw spring-boot:run
```

Server starts on **http://localhost:8080**

**Verify:** `GET http://localhost:8080/health` → `200 OK`

---

### 2 — Frontend (Next.js)

**Prerequisites:** Node.js ≥ 18

```powershell
cd frontend
```

Copy the example env and edit it:

```powershell
copy .env.example .env.local
# then open .env.local and set:
# NEXT_PUBLIC_API_BASE_URL=http://localhost:8080
```

> See [`frontend/.env.example`](frontend/.env.example) for the full variable list.

Install and run:

```powershell
npm install
npm run dev
```

Dashboard opens at **http://localhost:3000**

---

### 3 — Firmware (ESP32-S3 cart)

ESP-IDF rewrite of the original Arduino sketch (v0.15). Full guide:
[`documentation/firmware.md`](documentation/firmware.md); MQTT contract:
[`documentation/mqtt-contract.md`](documentation/mqtt-contract.md).

**Prerequisites:** ESP-IDF **v6.1.1**, ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM),
the team's firmware signing key at `firmware/keys/packcheck_signing_key.pem`
(never committed; ask the firmware owner).

```powershell
cd firmware
idf.py build
idf.py -p COMx flash monitor
```

After editing `sdkconfig.defaults`, delete `sdkconfig` once so the new values apply.

**Provisioning (USB only, once per cart):** in the monitor type `provision` and
enter cart ID, broker host/port and the cart's MQTT login (stored in flash,
survives updates). `show` prints the settings with the password hidden.

**Wi-Fi setup:** hold **WIFI_SETUP** while powering on; the cart opens a
`PackCheck-xxxx` hotspot and shows its password on screen. Pick the hotel
network on a phone.

**Updates:** signed over-the-air updates via MQTT + GitHub Releases
(team only). See [`documentation/firmware.md`](documentation/firmware.md#firmware-updates-ota).

---

## How Everything Connects

```
┌──────────┐   MQTT (TLS 8883)    ┌───────────────┐   REST/WS   ┌──────────┐
│  ESP32   │ ──────────────────►  │  EMQX Cloud   │ ──────────► │ Backend  │
│  Cart    │ ◄──────────────────  │  (broker)     │             │  :8080   │
└──────────┘  task / mode / ota   └───────────────┘             └─────┬────┘
                                                                      │ REST / WebSocket
                                                                ┌─────▼─────┐
                                                                │ Frontend  │
                                                                │  :3000    │
                                                                └───────────┘
                                                                      │
                                                                ┌─────▼─────┐
                                                                │ Firebase  │
                                                                │   RTDB    │
                                                                └───────────┘
```

---

## MQTT Topics

All topics are `packcheck/v1/hotel/{hotelId}/cart/{id}/...`, QoS 1. Full contract with payloads:
[`documentation/mqtt-contract.md`](documentation/mqtt-contract.md).

| Topic | Direction | Retain | Payload |
|---|---|---|---|
| `.../task` | Backend → Cart | never | `requestedFloor, requestedRoom, taskType, taskId` or `{action:"cancel", taskId}` |
| `.../mode` | Backend → Cart | yes | `mode` (ACTIVE / MAINTENANCE) |
| `.../status` | Cart → Backend | no | `taskStatus, taskId, occupancy, motion, floor, battery, fault` (sent only on change) |
| `.../online` | Cart / broker → Backend | yes | `online` true/false, `reason:"update"` before an update restart |
| `.../ota` | Team only → Cart | allowed | `version, url` of a signed release |
| `.../ota/state` | Cart → Team | yes | update progress and result |

Since firmware v0.15 the cart detects its floor itself (BLE beacons) and sends
`floor` in `status`; it no longer sends `bssids[]` and does not use `.../floor`.

---

## API Endpoints (Backend)

| Method | Path | Auth | Description |
|---|---|---|---|
| GET | `/health` | Public | Health check |
| POST | `/admin/login` | Public | Admin JWT login |
| POST | `/bellboy-head/register` | Public | Register bellboy head |
| POST | `/bellboy-head/login` | Public | Bellboy head JWT login |
| GET | `/packcheck/configuration` | Public | Hotel configuration |
| POST | `/packcheck/carts` | ADMIN | Register a cart |
| DELETE | `/packcheck/carts` | ADMIN | Remove a cart |
| PATCH | `/packcheck/carts/mode` | ADMIN | Change cart mode |
| POST | `/packcheck/floors` | ADMIN | Add a floor |
| DELETE | `/packcheck/floors` | ADMIN | Remove a floor |
| GET | `/packcheck/carts/active/count` | Auth | Active cart count |
| POST | `/packcheck/request` | Auth | Task management |
| GET | `/ws/**` | Public | WebSocket endpoint |

---

## Running Tests

**Frontend:**

```powershell
cd frontend
npm run lint
npm run test        # watch mode
npm run test:ci     # single run (CI)
npm run build
```

**Backend:**

```powershell
cd backend
./mvnw test
```

The GitHub Actions CI workflow runs these checks and builds the ESP32-S3
firmware with ESP-IDF v6.1.1 on pushes to `main`. On pull requests, the frontend, backend, and
firmware checks run without waiting for review, while the aggregate `All CI
checks` job remains failed until at least one designated reviewer other than
the PR author approves the latest commit. Firmware is build-checked (with a
throwaway CI signing key; the image is not published) because the repository
does not currently include hardware-independent firmware unit tests.

---

## Docker (Backend)

```powershell
cd backend
docker build -t packcheck-backend .
docker run -p 8080:8080 --env-file .env packcheck-backend
```

---

## Environment Files Summary

| File | Purpose |
|---|---|
| `frontend/.env.local` | Local dev overrides (gitignored) |
| [`frontend/.env.example`](frontend/.env.example) | Template — copy to `.env.local` |
| [`firmware/sdkconfig.defaults`](firmware/sdkconfig.defaults) | ESP-IDF build settings; cart ID and MQTT login are provisioned over USB, not compiled in |
| `backend` env vars | Runtime secrets via environment (see table above) |
