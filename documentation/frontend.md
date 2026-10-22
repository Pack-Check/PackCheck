# PackCheck — Comprehensive Frontend Technical Documentation

**Official Master Frontend Reference Document**  
**Version:** 4.0.0  
**Target Audience:** Senior Frontend Engineers, Technical Leads, and Full-Stack Developers  
**Scope:** Complete Next.js App Router Architecture, Components, Theme System, Authentication, and Operational State Engine  

**Related docs:** [components.md](./components.md) · [structure.md](./structure.md) · [changelog.md](./changelog.md) · [Documentation Index](./README.md) · [Root README](../README.md)

---

## 1. Project Overview

### What PackCheck Is
**PackCheck** is an operational intelligence and fleet telemetry platform custom-engineered for five-star and ultra-luxury hospitality properties (hotels, resorts, and sovereign estates). It unifies physical service cart hardware monitoring (Time-of-Flight sensors, telemetry indicators) with real-time digital command dashboards.

### Target Users
1. **Admins / Operations Directors (`admin` role):** Supervise property configuration, set up floors and cart allocations, manage Bellboy Head credentials (`BHXXX`), monitor department performance metrics, and oversee hotel operational efficiency.
2. **Bellboy Heads (`manager` role):** Handle real-time guest service dispatching, monitor active cart status (Available, In Transit, At Suite, Service Active), action luggage and room requests, and maintain priority log tracking.
3. **General Managers & Operations Executives:** Evaluate high-level operational telemetry, active service response speed, and compliance logs during property audits.

### Purpose & Philosophy
- **Purpose:** Eliminate manual paper logs, eliminate lost cart assets, reduce guest service wait times, and guarantee 100% verified service delivery without disrupting the guest experience.
- **Aesthetic Silence:** Passive telemetry running without disruptive acoustic or visual pollution in public guest spaces.
- **Sovereign Trust & Integrity:** Verifiable, accurate service delivery records.
- **Zero-Friction Operations:** Empowering hotel staff without administrative overhead.

---

## 2. Architecture

PackCheck implements a client-hydrated single-page operational workspace nested inside a Next.js 16 App Router architecture. High-performance 3D graphics rendered via WebGL interact with React state. Data persistence is decoupled behind `mockDb.ts`, enabling seamless transition to a production backend REST or GraphQL API.

---

## 3. Technology Stack

### Core Framework & Runtime
- **Next.js:** `16.2.6` (App Router architecture, Turbopack compiler)
- **React:** `19.2.4` (React Server Components, Hooks, Context API)
- **TypeScript:** `^5.0.0` (Strict mode type coverage)

### Styling & Design System
- **Vanilla CSS & Design Tokens:** `src/app/globals.css` with CSS custom properties (`var(--lux-bg)`, `var(--lux-gold)`, `var(--lux-text-primary)`, `var(--lux-border)`, etc.)
- **Tailwind CSS:** `^4.0.0` with `@tailwindcss/postcss` for utility layout positioning
- **next-themes:** `^0.4.6` for class-based (`dark`/`light`) root attribute toggling

### 3D Rendering & Animation Engine
- **Three.js:** `^0.184.0` (WebGL rendering pipeline)
- **React Three Fiber (@react-three/fiber):** `^9.6.1` (Declarative React bindings for Three.js)
- **React Three Drei (@react-three/drei):** `^10.7.7` (GLTF loaders, OrbitControls)
- **Framer Motion:** `^12.38.0` (UI animations, layout transitions, modal enter/exit states)
- **Lenis:** `^1.3.23` (Smooth scroll engine initialized on public landing pages)

### Icons, Notifications & Utilities
- **Lucide React:** `^1.16.0` (Lucide SVG icons across all interfaces)
- **Sonner:** `^2.0.7` (Custom luxury toast notifications via `toast.success`, `toast.error`)
- **clsx & tailwind-merge:** Utility helpers for conditional class name merging (`cn()`)

### Testing Framework
- **Vitest:** `^4.1.9` (Fast unit and integration test runner, 113 passing tests)

---

## 4. Application Routes

| Route Path | File Location | Access | Description & Components Used |
| :--- | :--- | :--- | :--- |
| `/` | `src/app/page.tsx` | Public / Protected | **Unauthenticated:** Public luxury pre-login experience (Hero, Precision Sensing ToF section, How It Works Teaser, Exclusive Access CTA). **Authenticated:** Renders `<HotelOpsWorkspace />`. |
| `/carts` | `src/app/carts/page.tsx` | Public Only | Smart Cart Series showcase page featuring interactive 3D cart showroom (`<ProductScene />`), hardware specifications, and system integration architecture. Redirects to `/` if authenticated. |
| `/about` | `src/app/about/page.tsx` | Public Only | Heritage & Brand Philosophy page detailing operational standards, problem breakdown, and engineering team. Redirects to `/` if authenticated. |
| `/dashboard` | `src/app/dashboard/page.tsx` | Helper Route | Client-side redirect helper executing `router.replace("/")` on mount. |

---

## 5. PRE-LOGIN EXPERIENCE

The Pre-Login portal delivers a luxury brand experience for hotel executives and decision-makers:

### 1. Home Page (`/`)
- **Hero Section (`#hero`):** Displays "Luxury Hospitality Operations" tagline, operational headline, CTA buttons, `HeroBackground`, and transparent 3D luggage cart render (`luggage_cart3.png`).
- **Precision Sensing (`#tof`):** `<PrecisionSensingSection />` featuring Time-of-Flight (ToF) dual-sensor schematic, animated measurement beams, distance readouts (`84.2 cm` / `82.7 cm`), and status indicators.
- **How It Works Teaser (`#teaser`):** Teaser block previewing the 5-step operational workflow from Request to Reset with link to `/carts`.
- **Exclusive Access CTA (`#cta`):** Private demonstration request section with mailto integration for General Managers.

### 2. Carts Page (`/carts`)
- Interactive 3D WebGL cart showroom with orbital rotation.
- Tabbed hardware specifications (Chassis, Telemetry, Sensors).
- Deep dives into passive telemetry and system integrations.

### 3. About Page (`/about`)
- **What Is PackCheck:** Editorial overview of fleet intelligence.
- **The Problem We're Solving:** 6-step breakdown of traditional hotel service friction.
- **The PackCheck Approach:** 4 operational pillars (Visibility, Coordination, Precision, Experience).
- **Leadership & Engineering Team:** Profile cards for key team members.

### 4. Authentication Modal (`AuthModal`)
- Modal overlay triggered by Navbar/Hero buttons.
- Tabbed role switching between Admin / Bellboy Head login (`LoginForm`) and Admin property registration (`RegisterForm`).

---

## 6. POST-LOGIN EXPERIENCE

When authenticated, `src/app/page.tsx` renders the operational command center `<HotelOpsWorkspace />`:

### 1. Setup Wizard (First-Time Onboarding Gate)
When `hotelConfig.setupCompleted` is `false`, `<HotelOpsWorkspace />` intercepts rendering to display `<SetupWizard />`:
- **Step 1:** Property Profile (Hotel Name, City, State, Country, Area Code).
- **Step 2:** Floor Count (1–200 floors).
- **Step 3:** Fleet Allocation (1–500 service carts).
- Completing the wizard executes `setupHotel()`, saving `setupCompleted: true` to `localStorage` and opening the main workspace.

### 2. Fleet Operations Tab (`overview` / `carts`)
- Real-time fleet status tracking (Available, In Transit, At Suite, Service Active).
- Floor-by-floor filtering and search.
- Battery level monitoring and manual cart status toggles.
- Add Cart dialog and 3D WebGL hardware preview card.

### 3. Request Activity Tab (`requests`)
- Guest service request queue (Luggage, Room Service, Amenities).
- Create Request modal featuring `<NumericKeypadInput />` for room entry.
- Smart cart assignment to active requests.
- 6-stage request lifecycle advancement (`Sent` → `Waiting` → `In Progress` → `Cart Reached Guest` → `Completed`).

### 4. Bellboy Heads Administration Tab (`managers`)
- Admin-only supervision of Bellboy Head staff.
- Provision new Bellboy Head UID (`BHXXX`), auto-generate password, toggle account enable/disable, copy credentials, and delete accounts.

### 5. Hotel Configuration Tab (`config`)
- Hotel property profile management (Hotel name, location coordinates, contact details, total floor count, total cart quota).

---

## 7. Authentication Flow

Authentication is managed client-side by `AuthContext.tsx` with persistence in `localStorage`.

### Roles & Credentials
1. **Admin (`admin`):** Full property administrative authority. Admin credentials (`email`, `passwordText`, `name`) are stored in `admin_credentials` upon property registration.
2. **Bellboy Head (`manager`):** Front desk operational role. Authorized via Bellboy Head UID (`BHXXX`) and password stored in `hotel_managers`.

### Property Registration & Reset
When an Admin registers via `RegisterForm`:
- Admin credentials are saved to `admin_credentials`.
- Previous hotel data (`hotel_config`, `hotel_carts`, `hotel_floors`, `hotel_requests`, `hotel_managers`) is cleared from `localStorage`.
- The user is logged in with `setupCompleted: false`, automatically opening the Setup Wizard.

---

## 8. State Management

- **React State (`useState`):** Local component UI state (active tabs, modal visibility, form inputs, filter queries).
- **Auth Context (`AuthContext`):** Source of truth for `user`, `hotelConfig`, `carts`, `floors`, `requests`, and `managers`.
- **Theme Context (`ThemeContext`):** Source of truth for `isDark` and `toggleTheme()`.
- **Data Persistence (`mockDb.ts`):** Syncs all state changes to browser `localStorage` under keys `hotel_user`, `hotel_config`, `hotel_carts`, `hotel_floors`, `hotel_requests`, `hotel_managers`, and `admin_credentials`.

---

## 9. Theme System

PackCheck features a luxury dual theme system (**Dark Mode** and **Light Mode**).

- `ThemeProvider` wraps the application with `next-themes`, setting `dark` or `light` on `<html>`.
- CSS custom properties in `globals.css` define theme colors:

```css
:root {
  --lux-bg: #F7F5F0;
  --lux-bg-card: #FFFFFF;
  --lux-text-primary: #1A1917;
  --lux-text-muted: #706D65;
  --lux-gold: #C5A059;
  --lux-border: #E5E2DA;
}

.dark {
  --lux-bg: #0C0D0E;
  --lux-bg-card: #141619;
  --lux-text-primary: #F3F3F3;
  --lux-text-muted: #8E939D;
  --lux-gold: #D4AF37;
  --lux-border: #22262B;
}
```

- Background components (`ThemeAwareBackground`) transition smoothly on theme change.
- `ProductScene.tsx` reads `isDark` to dynamically adjust WebGL ambient lighting and particle effects.

---

## 10. 3D / WebGL System

- **Model:** `public/models/Check-newcart.glb` (49.65 MB 3D GLTF cart model).
- **Loader:** `<PackCheckModel />` (`src/components/PackCheckModel.tsx`) loads geometry and applies custom PBR metallic/roughness material properties.
- **Canvas:** `<ProductScene />` (`src/components/ProductScene.tsx`) creates an R3F WebGL canvas with studio lighting, camera controls, and mouse tilt interaction.
- **Resilience:** `<EnvironmentErrorBoundary>` wraps Drei `<Environment>` HDR map fetching to prevent crashes if external CDN map requests fail.

---

## 11. Asset Architecture

- **`public/models/Check-newcart.glb`:** Primary active 3D cart GLTF model.
- **`public/images/`:** Renders and backgrounds (`luggage_cart3.png`, `logoo.png`, `black_theme.png`, `white_theme.png`, `pp.png`, `gg.png`).

---

## 12. Data Persistence Layer (`mockDb.ts`)

| LocalStorage Key | Data Stored | Description |
| :--- | :--- | :--- |
| `hotel_user` | `User` object | Current authenticated session state |
| `admin_credentials` | `AdminCredentials` | Admin email, name, and password |
| `hotel_config` | `HotelConfig` | Property profile and setup completion status |
| `hotel_carts` | `Cart[]` | Smart cart fleet list and statuses |
| `hotel_floors` | `Floor[]` | Property floor records |
| `hotel_requests` | `GuestRequest[]` | Guest service request logs |
| `hotel_managers` | `Manager[]` | Bellboy Head account records |

---

## 13. Testing Framework

- Unit and integration tests run via **Vitest**.
- **Test Suites (4 passing suites, 113 total tests):**
  - `src/__tests__/keypad.test.ts` (NumericKeypadInput behavior)
  - `src/__tests__/request-lifecycle.test.ts` (6-stage request stage progression)
  - `src/__tests__/audit-exploration.test.ts` (Database & component structure assertions)
  - `src/__tests__/preservation.test.ts` (Component preservation & feature integrity)

---

## 14. Performance Optimization

- Next.js 16 Turbopack compiler for fast build and HMR times.
- Lenis smooth scroll engine initialized on public landing pages.
- WebP image assets for background layers (`image-a.webp`, `image-b.webp`).
- Dynamic imports (`next/dynamic` with `ssr: false`) for WebGL canvas components.

---

## 15. Current Limitations

- **Persistence:** Operates on browser `localStorage` via `mockDb.ts`. Remote database synchronization (PostgreSQL / Firebase Realtime DB) requires backend integration.
- **Hardware Telemetry:** ToF sensor readings and cart status updates are simulated on the frontend; integration with physical ESP32 microcontrollers is planned for production hardware deployment.

---

## 16. Current Project Status

- **Status:** **Production-Ready Frontend**.
- **Build Status:** Next.js 16 Turbopack production build compiles with Exit Code 0 (`npm run build`).
- **Test Suite Status:** 100% passing (113/113 tests).
