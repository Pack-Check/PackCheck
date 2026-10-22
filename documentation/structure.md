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
├── firmware/         ← ESP32 Arduino firmware (C++)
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
│   │   │   │                                       Topics: packcheck/v1/cart/{id}/{status|task|floor|mode}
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

## `firmware/` — ESP32 Arduino Sketch

```
firmware/
├── PackCheck.ino            ← Main sketch: setup() + loop() entry point
├── Config.h                 ← All compile-time constants (pins, CART_ID, MQTT server, I2C addrs)
│
├── MQTTManager.cpp / .h     ← HiveMQ TLS connection, publish, subscribe (PubSubClient)
├── NetworkManager.cpp / .h  ← WiFiManager captive portal, reconnect logic
├── SecurityManager.cpp / .h ← HMAC-SHA256 message signing; NVS credential storage
├── OTAManager.cpp / .h      ← ArduinoOTA over-the-air update handler
│
├── TOFSensor.cpp / .h       ← Dual VL53L0X Time-of-Flight occupancy detection
├── MPUManager.cpp / .h      ← MPU6050 IMU — motion/tilt detection
├── Occupancy.cpp / .h       ← Occupancy state machine (AVAILABLE / OCCUPIED)
├── Motion.cpp / .h          ← Motion state (MOVING / STATIONARY)
├── BSSIDHasher.cpp / .h     ← Scans Wi-Fi BSSIDs, hashes for floor fingerprinting
│
├── DisplayManager.cpp / .h  ← High-level display state machine
├── TFTDisplay.cpp / .h      ← ILI9341 TFT rendering (status, floor, task overlays)
├── TFT_Setup.h              ← TFT_eSPI pin / driver configuration
├── DGUS.cpp / .h            ← DWIN UART serial display protocol
├── DisplayPowerManager.cpp / .h ← Display sleep/wake on inactivity
├── TouchHandler.cpp / .h    ← Touch input events from TFT
│
├── TaskManager.cpp / .h     ← Receives MQTT task payload, drives task lifecycle
├── FloorManager.cpp / .h    ← Receives floor update from backend
├── ModeManager.cpp / .h     ← ACTIVE / MAINTENANCE mode switching
├── BatteryManager.cpp / .h  ← Battery voltage ADC reading & level calculation
├── SensorPowerManager.cpp / .h ← Controls power rails to sensors
│
├── Buttons.cpp / .h         ← Physical button debounce & event dispatch
├── Buzzer.cpp / .h          ← Passive buzzer tone sequences
├── Calibration.cpp / .h     ← TOF sensor calibration routines
├── DummyData.cpp / .h       ← Stub data for offline/debug builds
│
└── PackCheck_Logo.h         ← Logo bitmap (322 KB, stored as PROGMEM byte array)
```

**Flash instructions:** Open `PackCheck.ino` in Arduino IDE 2.x → select `ESP32S3 Dev Module` → flash.  
**First-time credential provisioning:** Open Serial Monitor @ 115200 baud → type `PROVISION` within 5 seconds.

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
├── prd.txt          ← Plain-text Product Requirements Document v1.3
└── prd.docx         ← Original locked PRD (Word format)
```

> `structure.md` is this file.
