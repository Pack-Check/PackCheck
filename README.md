# PackCheck

**Smart hotel luggage-cart management system** — ESP32 firmware + Spring Boot backend + Next.js frontend.

---

## Project Structure

```
Pack Check/
├── .gitignore       ← Root Git ignore rules
├── backend/         ← Spring Boot REST API (Java 17 / Maven)
├── documentation/   ← Product requirements, specs, changelog, and architecture docs
├── firmware/        ← ESP32 Arduino sketch (C++)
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
| `MQTT_BROKER` | `d6e2ff4a97ca...hivemq.cloud` | HiveMQ broker hostname |
| `MQTT_USERNAME` | `packCheck` | MQTT user |
| `MQTT_PASSWORD` | `PackCheck-26` | MQTT password |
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

### 3 — Firmware (ESP32)

**Prerequisites:** Arduino IDE 2.x with ESP32 board support

**Required libraries** (install via Library Manager):
- `PubSubClient` — MQTT
- `ArduinoJson` — JSON
- `WiFiManager` — captive-portal Wi-Fi setup
- `VL53L0X` — Time-of-Flight sensors
- `Adafruit_MPU6050` + `Adafruit_Sensor`
- `TFT_eSPI` — TFT display

**Steps:**

1. Open [`firmware/PackCheck.ino`](firmware/PackCheck.ino) in Arduino IDE
2. Configure [`firmware/Config.h`](firmware/Config.h) if needed (CART_ID, MQTT_SERVER, pin assignments, etc.)
3. Select **Board:** `ESP32S3 Dev Module` (or your specific variant)
4. Flash the firmware

**First-time MQTT credential provisioning:**

After flashing, open Serial Monitor at `115200 baud`. Within the 5-second provisioning window, type:

```
PROVISION
```

Then enter MQTT username, password, and HMAC key when prompted. Credentials are stored in NVS and persist across reboots.

**Wi-Fi setup:**

Hold **GPIO 17** (WIFI_SETUP_BUTTON) during boot to launch the `PackCheck-Setup` captive portal AP.

---

## How Everything Connects

```
┌──────────┐   MQTT (TLS 8883)    ┌───────────────┐   REST/WS   ┌──────────┐
│  ESP32   │ ──────────────────►  │  HiveMQ Cloud │ ──────────► │ Backend  │
│  Cart    │ ◄──────────────────  │  (broker)     │             │  :8080   │
└──────────┘  task / floor / mode └───────────────┘             └─────┬────┘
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

| Topic | Direction | Payload |
|---|---|---|
| `packcheck/v1/cart/{id}/status` | Cart → Backend | JSON: taskStatus, occupancy, motion, battery, bssids[] |
| `packcheck/v1/cart/{id}/task` | Backend → Cart | JSON: requestedFloor, requestedRoom, taskType |
| `packcheck/v1/cart/{id}/floor` | Backend → Cart | JSON: floor |
| `packcheck/v1/cart/{id}/mode` | Backend → Cart | JSON: mode (ACTIVE / MAINTENANCE) |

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
| POST | `/packcheck/request` | Auth | Create task request |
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

The GitHub Actions CI workflow runs these checks and compiles the ESP32-S3
firmware on pushes to `main`. On pull requests, the frontend, backend, and
firmware checks run without waiting for review, while the aggregate `All CI
checks` job remains failed until at least one designated reviewer other than
the PR author approves the latest commit. Firmware is compile-checked because
the repository does not currently include hardware-independent firmware unit
tests.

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
| [`firmware/Config.h`](firmware/Config.h) | Compile-time ESP32 constants (pins, MQTT server, CART_ID) |
| `backend` env vars | Runtime secrets via environment (see table above) |
