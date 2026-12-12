# PackCheck — Project Structure Reference

**Current as of:** October 2026  
**Reflects the actual repository layout after reorganization.**

**Related docs:** [frontend.md](./frontend.md) · [components.md](./components.md) · [changelog.md](./changelog.md) · [Documentation Index](./README.md) · [Root README](../README.md)

---

## Repository Root

```
Pack Check/
├── .gitignore        ← Root Git ignore rules (OS, IDE, build artifacts, env secrets)
├── backend/          ← Spring Boot REST API (Java 17 / Maven)
├── documentation/    ← All project documentation (you are here)
├── firmware/         ← ESP32-S3 cart firmware (ESP-IDF v6.1, C++)
├── frontend/         ← Next.js 16 web dashboard (TypeScript)
└── README.md         ← Root quick-start guide
```

---

## `backend/` — Spring Boot API

```
backend/
├── src/
│   ├── main/
│   │   ├── java/com/hotel/packcheck/
│   │   │   ├── config/
│   │   │   │   ├── FirebaseConfig.java          ← Firebase Admin SDK initialisation
│   │   │   │   ├── MqttConfig.java              ← MQTT broker properties (@ConfigurationProperties)
│   │   │   │   └── WebSocketConfig.java         ← STOMP/SockJS WebSocket setup (/ws endpoint)
│   │   │   │
│   │   │   ├── controller/
│   │   │   │   ├── AdminAuthenticationController.java   ← POST /admin/login
│   │   │   │   ├── BellboyHeadController.java           ← POST /bellboy-head/{login,register}, DELETE /bellboy-head
│   │   │   │   ├── CartController.java                  ← CRUD /packcheck/carts, PATCH /carts/mode, GET /carts/active/count
│   │   │   │   ├── FloorController.java                 ← POST/DELETE /packcheck/floors
│   │   │   │   ├── HealthController.java                ← GET /health
│   │   │   │   ├── HotelConfigurationController.java    ← POST/PATCH /packcheck/configuration
│   │   │   │   └── TaskController.java                  ← POST /packcheck/request
│   │   │   │
│   │   │   ├── dto/                             ← Request/Response POJOs (no logic)
│   │   │   │   ├── AdminLoginRequest/Response.java
│   │   │   │   ├── BellboyHead{Login,Registration,Delete}*.java
│   │   │   │   ├── Cart{CountResponse,ModeRequest,RegistrationRequest,Response,StatusMessage}.java
│   │   │   │   ├── CartWebSocketStatus.java
│   │   │   │   ├── BssidReading.java
│   │   │   │   ├── Floor{Request,Response}.java
│   │   │   │   ├── HotelConfiguration{Request,Response}.java
│   │   │   │   ├── HotelDetailsUpdateRequest.java
│   │   │   │   └── TaskRequest.java
│   │   │   │
│   │   │   ├── entity/                          ← JPA entities (PostgreSQL tables)
│   │   │   │   ├── Admin.java                   ← Admin account
│   │   │   │   ├── BellboyHead.java             ← Bellboy head staff account
│   │   │   │   ├── Cart.java                    ← Physical cart record
│   │   │   │   ├── Floor.java                   ← Hotel floor + BSSID fingerprints
│   │   │   │   └── Hotel.java                   ← Hotel property
│   │   │   │
│   │   │   ├── enums/
│   │   │   │   ├── CartMode.java                ← ACTIVE | MAINTENANCE
│   │   │   │   └── TaskType.java                ← LUGGAGE | ROOM_SERVICE | AMENITY | etc.
│   │   │   │
│   │   │   ├── mqtt/
│   │   │   │   └── MqttService.java             ← HiveMQ TLS connection, subscriber, publisher
│   │   │   │                                       Topics: packcheck/v1/hotel/{hotelId}/cart/{id}/{status|task|floor|mode}
│   │   │   │
│   │   │   ├── repository/                      ← Spring Data JPA interfaces
│   │   │   │   ├── AdminRepository.java
│   │   │   │   ├── BellboyHeadRepository.java
│   │   │   │   ├── CartRepository.java
│   │   │   │   ├── FloorRepository.java
│   │   │   │   └── HotelRepository.java
│   │   │   │
│   │   │   ├── security/
│   │   │   │   ├── AdminUserDetails / Service.java        ← Admin Spring Security principal
│   │   │   │   ├── BellboyHeadUserDetails / Service.java  ← Bellboy Head principal
│   │   │   │   ├── GoogleOAuth2SuccessHandler.java        ← Google OAuth2 post-auth logic
│   │   │   │   ├── JwtAuthFilter.java                     ← JWT extraction & validation filter
│   │   │   │   ├── JwtUtility.java                        ← Token generation & parsing
│   │   │   │   ├── PasswordConfig.java                    ← BCrypt bean
│   │   │   │   └── SecurityConfig.java                    ← Filter chain, CORS, endpoint rules
│   │   │   │
│   │   │   ├── service/
│   │   │   │   ├── AdminAuthenticationService.java
│   │   │   │   ├── BellboyHeadAuthenticationService.java
│   │   │   │   ├── BellboyHeadService.java
│   │   │   │   ├── CartFloorStateService.java       ← In-memory last-known-floor tracker
│   │   │   │   ├── CartService.java
│   │   │   │   ├── CartWebSocketService.java        ← Broadcasts cart updates over STOMP
│   │   │   │   ├── FirebaseRealtimeService.java     ← Writes cart state to Firebase RTDB
│   │   │   │   ├── FloorConfigurationService.java   ← BSSID fingerprint → floor matching
│   │   │   │   ├── FloorService.java
│   │   │   │   ├── HotelConfigurationService.java
│   │   │   │   ├── HotelService.java
│   │   │   │   └── TaskService.java                 ← Validates cart ownership, dispatches MQTT task
│   │   │   │
│   │   │   └── PackcheckApplication.java            ← Main entry point (@SpringBootApplication)
│   │   │
│   │   └── resources/
│   │       └── application.yaml                     ← DB, MQTT, JWT, Firebase, CORS config
│   │
│   └── test/java/com/hotel/packcheck/
│       └── PackcheckApplicationTests.java
│
├── Dockerfile                                       ← Docker image definition
├── mvnw / mvnw.cmd                                  ← Maven wrapper scripts
└── pom.xml                                          ← Dependencies & build config
```

**Key environment variables required at runtime:**
`DB_URL`, `DB_USERNAME`, `DB_PASSWORD`, `JWT_SECRET`, `JWT_EXPIRATION`, `MQTT_BROKER`, `MQTT_USERNAME`, `MQTT_PASSWORD`, `GOOGLE_CLIENT_ID`, `GOOGLE_CLIENT_SECRET`, `FIREBASE_DATABASE_URL`, `FIREBASE_CREDENTIALS_PATH`, `FRONTEND_URL`

---

## `firmware/` — ESP32-S3 Cart Firmware (ESP-IDF)

Rewritten from the Arduino sketch in v0.15. Architecture and behaviour:
[firmware.md](./firmware.md). MQTT contract: [mqtt-contract.md](./mqtt-contract.md).

```
firmware/
├── CMakeLists.txt           ← Project file; PROJECT_VER = firmware version
├── sdkconfig.defaults       ← All build settings (PSRAM, TLS, BLE, OTA signing, power management)
├── partitions.csv           ← Two OTA slots, core dump, storage (16 MB flash)
├── README.md                ← Build, provisioning, MQTT, OTA release steps
├── tools/gen_fonts.py       ← Regenerates main/ui/fonts (rarely needed)
├── keys/                    ← Signing key — local only, NEVER committed (gitignored)
└── main/
    ├── main.cpp             ← Startup order: storage, settings, power, heartbeat, BLE, tasks
    ├── idf_component.yml    ← External components (MQTT client, cJSON)
    ├── board/
    │   └── board_pins.h     ← Every GPIO in one place
    ├── core/
    │   ├── app_task         ← Main loop (core 1): sensors, task flow, status, ACTIVE / IDLE
    │   ├── power            ← Automatic light sleep, wake sources, pin hold
    │   ├── heartbeat        ← Alive log with memory figures
    │   ├── system_info      ← Boot banner, reset reason
    │   └── clock.h          ← Millisecond time source
    ├── drivers/             ← Hardware only, no business logic
    │   ├── buttons          ← Debounced Pressed / Released / Click / LongPress
    │   ├── buzzer           ← Non-blocking beep patterns
    │   ├── i2c_bus          ← Shared I2C bus
    │   ├── mpu6050          ← IMU, burst read, wake-on-motion
    │   ├── vl53l0x          ← Time-of-flight sensor
    │   ├── fuel_gauge       ← MAX1704x battery gauge
    │   └── ili9341          ← 240x320 SPI TFT
    ├── services/
    │   ├── tof              ← Both distance sensors: filtering, no-target, sleep / wake
    │   ├── occupancy        ← EMPTY / OCCUPIED with the 1.5 s rule
    │   ├── motion           ← MOVING / STATIONARY, gyro offset learning
    │   ├── calibration      ← Empty-cart distances + mounting tilt (flash)
    │   ├── battery          ← Voltage, %, low / critical
    │   ├── ble_scan         ← Passive NimBLE scan, iBeacon parsing
    │   ├── beacons          ← Beacons registered by MAC
    │   ├── floor_detect     ← Floor decision rule, threshold, scan on / off
    │   └── floor_history    ← 48-event floor diary (flash)
    ├── app/
    │   └── task             ← Bellboy task state machine (pure logic)
    ├── net/
    │   ├── net_task         ← Network task (core 0)
    │   ├── net_bus          ← The only link between app task and network task
    │   ├── wifi, setup_portal ← Hotel Wi-Fi + setup hotspot and phone page
    │   ├── mqtt_link        ← TLS MQTT, topics, offline queue, Last Will
    │   ├── ota, ota_config.h ← Signed update download, retries, rollback; allowed URL prefix
    │   └── cart_config, console ← Cart ID / broker login in flash; USB commands
    └── ui/                  ← Pages, drawing, PSRAM frame buffer, fonts, logo (own task)
```

**Build:** `cd firmware && idf.py build` (ESP-IDF v6.1.1, signing key required locally).
**Provisioning:** USB console → `provision` (cart ID, broker, MQTT login).

---

## `frontend/` — Next.js Dashboard

```
frontend/
├── src/
│   ├── app/                             ← Next.js App Router pages
│   │   ├── layout.tsx                   ← Root layout: fonts, ThemeProvider, AuthProvider, Navbar, Footer
│   │   ├── globals.css                  ← Design system: CSS custom properties (--lux-*), global resets
│   │   ├── page.tsx                     ← / : pre-login landing OR authenticated HotelOpsWorkspace
│   │   ├── favicon.ico
│   │   ├── about/page.tsx               ← /about : brand philosophy page (public only)
│   │   ├── carts/page.tsx               ← /carts : 3D cart showroom page (public only)
│   │   └── dashboard/page.tsx           ← /dashboard : redirect helper → /
│   │
│   ├── components/
│   │   ├── HotelOpsWorkspace.tsx        ← Main authenticated dashboard (121 KB — all tabs)
│   │   ├── AuthModal.tsx                ← Login / Register modal overlay
│   │   ├── LoginForm.tsx                ← Admin + Bellboy Head sign-in
│   │   ├── RegisterForm.tsx             ← Admin property registration
│   │   ├── NumericKeypadInput.tsx       ← Touch keypad for room number entry
│   │   ├── ProductScene.tsx             ← R3F WebGL canvas with 3D cart model
│   │   ├── PackCheckModel.tsx           ← GLTF loader for Check-newcart.glb
│   │   ├── PrecisionSensingSection.tsx  ← ToF sensor schematic feature section
│   │   ├── ThemeToggle.tsx              ← Dark / light mode button
│   │   ├── theme-provider.tsx           ← next-themes ThemeProvider wrapper
│   │   │
│   │   ├── backgrounds/
│   │   │   ├── HeroBackground.tsx       ← Hero section background (theme-aware)
│   │   │   ├── ThemeAwareBackground.tsx ← Reusable theme-switching background image
│   │   │   └── index.ts                 ← Barrel export
│   │   │
│   │   ├── layout/
│   │   │   ├── Navbar.tsx               ← Fixed top nav: links, auth trigger, theme toggle
│   │   │   ├── Footer.tsx               ← Site-wide footer
│   │   │   └── PackCheckBrand.tsx       ← Logo + wordmark component
│   │   │
│   │   ├── three/
│   │   │   ├── StarField.tsx            ← Animated particle star field (dark mode)
│   │   │   ├── StudioLighting.tsx       ← Three.js studio lighting rig
│   │   │   └── sceneTokens.ts           ← Scene colour/material constants
│   │   │
│   │   └── ui/
│   │       └── sonner.tsx               ← Toaster component (Sonner notifications)
│   │
│   ├── context/
│   │   ├── AuthContext.tsx              ← Auth state, hotel config, carts, floors, requests, managers
│   │   └── ThemeContext.tsx             ← isDark flag + toggleTheme()
│   │
│   ├── features/
│   │   └── marketing/
│   │       └── components/
│   │           ├── Label.tsx            ← Eyebrow/label text component
│   │           └── index.ts             ← Barrel export
│   │
│   ├── hooks/                           ← (reserved for custom hooks)
│   │
│   ├── lib/
│   │   ├── apiConfig.ts                 ← API_BASE_URL from NEXT_PUBLIC_API_BASE_URL env var
│   │   ├── firebase.ts                  ← Firebase Realtime DB client initialisation
│   │   ├── hotelData.ts                 ← Default hotel seed data & parsers
│   │   ├── mockDb.ts                    ← TypeScript interfaces + localStorage read/write helpers
│   │   └── utils.ts                     ← cn() className utility (clsx + tailwind-merge)
│   │
│   ├── types/
│   │   └── globals.d.ts                 ← Global ambient type declarations
│   │
│   └── __tests__/
│       ├── audit-exploration.test.ts    ← DB & component structure assertions
│       ├── keypad.test.ts               ← NumericKeypadInput unit tests
│       ├── preservation.test.ts         ← Component preservation & feature integrity
│       └── request-lifecycle.test.ts    ← 6-stage request lifecycle tests
│
├── public/
│   ├── images/
│   │   ├── logoo.png                    ← Brand logo
│   │   ├── luggage_cart3.png            ← Transparent cart PNG (hero section)
│   │   ├── black_theme.png              ← Dark hero background
│   │   ├── white_theme.png              ← Light hero background
│   │   ├── pp.png                       ← Dark theme section background
│   │   └── gg.png                       ← Light theme section background
│   └── models/
│       └── Check-newcart.glb            ← 3D luggage cart GLTF model (49.6 MB)
│
├── .env.example                         ← Template: set NEXT_PUBLIC_API_BASE_URL
├── .env.local                           ← Local dev overrides (gitignored)
├── next.config.ts                       ← output: "export" (static site), Turbopack root
├── package.json                         ← Scripts: dev, build, test, test:ci
├── tsconfig.json                        ← Path alias: @/* → ./src/*
├── vitest.config.ts                     ← Vitest test runner config
├── eslint.config.mjs                    ← ESLint rules
├── DEPLOYMENT.md                        ← Deployment notes
└── AGENTS.md                            ← AI agent context for this folder
```

---

## `documentation/` — Project Documentation

```
documentation/
├── README.md        ← Index: what each file is for + reading order
├── changelog.md     ← Full session-by-session change log
├── frontend.md      ← Master frontend reference: architecture, routes, auth, theme, state
├── components.md    ← Per-component technical spec (location, deps, purpose)
├── firmware.md      ← Cart firmware architecture & device guide (v0.15)
├── mqtt-contract.md ← MQTT topics and payloads between carts and backend
├── prd.txt          ← Plain-text Product Requirements Document v1.3
└── prd.docx         ← Original locked PRD (Word format)
```

> `structure.md` is this file.
