# PackCheck — Component Reference Manual

**Detailed Technical Specification for All Active React Components**  
**Related docs:** [frontend.md](./frontend.md) · [structure.md](./structure.md) · [changelog.md](./changelog.md) · [Documentation Index](./README.md) · [Root README](../README.md)

---

## 1. Primary Workspace & Core Components

### `<HotelOpsWorkspace />`
- **Location:** `src/components/HotelOpsWorkspace.tsx`
- **Purpose:** Primary operational dashboard for authenticated Admins and Bellboy Heads. Also houses the initial **Setup Wizard** gate for newly registered, unconfigured hotel accounts.
- **Used By:** `src/app/page.tsx` (when authenticated).
- **Dependencies:** `AuthContext`, `ThemeContext`, `NumericKeypadInput`, `ProductScene`, `lucide-react`, `mockDb.ts`.
- **Current Status:** Active & Production Ready.
- **Key Sub-Views & Tabs:**
  1. `SetupWizard`: Step-by-step onboarding wizard (Hotel details, floor count, cart fleet allocation) triggered on initial login.
  2. `Fleet Operations` (`overview` / `fleet`): Live cart fleet list, floor filtering, battery level monitoring, manual status toggle, add cart dialog, and 3D WebGL hardware preview card.
  3. `Request Activity` (`requests`): Guest service request log, request dispatch modal with `NumericKeypadInput`, cart assignment, and 6-stage lifecycle progression (`Sent` → `Waiting` → `In Progress` → `Cart Reached Guest` → `Completed`).
  4. `Bellboy Heads Administration` (`managers`): Admin-only management panel for Bellboy Head credentials (create UID `BHXXX`, auto-generate password, toggle enable/disable, delete).
  5. `Hotel Configuration` (`config`): Property profile configuration (Hotel name, location, total floors, total cart capacity).

---

### `<NumericKeypadInput />`
- **Location:** `src/components/NumericKeypadInput.tsx`
- **Purpose:** Reusable touch-friendly numeric keypad popover for entering room numbers in guest service requests.
- **Used By:** `HotelOpsWorkspace.tsx` (Create Request Modal).
- **Dependencies:** `framer-motion`, `lucide-react`.
- **Current Status:** Active & Production Ready.

---

## 2. 3D WebGL Components

### `<ProductScene />`
- **Location:** `src/components/ProductScene.tsx`
- **Purpose:** Renders the interactive 3D Smart Cart model inside a high-performance WebGL Canvas using `@react-three/fiber` and `@react-three/drei`.
- **Used By:** `src/app/carts/page.tsx`, `HotelOpsWorkspace.tsx` (3D preview card).
- **Dependencies:** `three`, `@react-three/fiber`, `@react-three/drei`, `ThemeContext`, `PackCheckModel.tsx`.
- **Current Status:** Active & Production Ready.
- **Key Features:**
  - Theme Adaptation: Adjusts particle systems and ambient lighting based on `isDark`.
  - Fullscreen Quick Look modal with reset view, auto-rotate toggle, and ESC close.
  - Cursor Tracking: Smoothly tilts and rotates the cart model on mouse movement.

---

### `<PackCheckModel />`
- **Location:** `src/components/PackCheckModel.tsx`
- **Purpose:** Uses `useGLTF("/models/Check-newcart.glb")` to load and render the 3D luggage cart geometry in Three.js scenes with custom material properties.
- **Used By:** `ProductScene.tsx`.
- **Dependencies:** `@react-three/drei`, `three`.
- **Current Status:** Active & Production Ready.

---

## 3. Pre-Login Landing & Feature Components

### `<HeroBackground />`
- **Location:** `src/components/backgrounds/HeroBackground.tsx`
- **Purpose:** Renders the pixel-perfect background for the Hero section ("Luxury Hospitality Operations") supporting smooth dark/light theme background switching.
- **Used By:** `src/app/page.tsx`.
- **Dependencies:** `ThemeContext`.
- **Current Status:** Active & Approved.

---

### `<PrecisionSensingSection />`
- **Location:** `src/components/PrecisionSensingSection.tsx`
- **Purpose:** Full-viewport feature section showcasing the Time-of-Flight (ToF) dual-sensor telemetry system. Includes interactive SVG schematic, animated measurement beams, live distance readouts, and status badge.
- **Used By:** `src/app/page.tsx` (`#tof` section).
- **Dependencies:** `framer-motion`, `ThemeAwareBackground.tsx`, `ThemeContext`.
- **Current Status:** Active & Approved.

---

### `<ThemeAwareBackground />`
- **Location:** `src/components/backgrounds/ThemeAwareBackground.tsx`
- **Purpose:** Manages background image rendering across pre-login sections with theme-aware crossfading.
- **Used By:** `src/app/page.tsx`, `src/app/carts/page.tsx`, `src/app/about/page.tsx`, `PrecisionSensingSection.tsx`.
- **Dependencies:** `ThemeContext`.
- **Current Status:** Active & Production Ready.

---

## 4. Authentication & Form Components

### `<AuthModal />`
- **Location:** `src/components/AuthModal.tsx`
- **Purpose:** Floating modal container triggered by "Login" or "Request a Demonstration" buttons in Navbar and Hero. Features tabbed role switching between Admin / Bellboy Head login (`<LoginForm />`) and property registration (`<RegisterForm />`).
- **Used By:** `Navbar.tsx`.
- **Dependencies:** `framer-motion`, `LoginForm.tsx`, `RegisterForm.tsx`, `useAuth`.
- **Current Status:** Active & Production Ready.

---

### `<LoginForm />`
- **Location:** `src/components/LoginForm.tsx`
- **Purpose:** Role-based sign-in form for Admins and Bellboy Heads.
  - **Admin Mode:** Validates email and password against stored credentials (`admin_credentials` in localStorage).
  - **Bellboy Head Mode:** Validates Bellboy Head UID (`BHXXX`) and password against manager records in `hotel_managers`.
- **Used By:** `AuthModal.tsx`.
- **Dependencies:** `AuthContext`, `mockDb.ts`, `lucide-react`, `sonner`.
- **Current Status:** Active & Production Ready.

---

### `<RegisterForm />`
- **Location:** `src/components/RegisterForm.tsx`
- **Purpose:** Admin property registration form. Collects name, email, and password, persists admin credentials via `saveAdminCredentials()`, clears old local storage state, and logs user in to launch the Setup Wizard.
- **Used By:** `AuthModal.tsx`.
- **Dependencies:** `AuthContext`, `mockDb.ts`, `sonner`.
- **Current Status:** Active & Production Ready.

---

## 5. Global Layout Components

### `<Navbar />`
- **Location:** `src/components/layout/Navbar.tsx`
- **Purpose:** Fixed top header with luxury glassmorphism background, brand logo (`logoo.png`), page navigation links (`/`, `/carts`, `/about`), theme toggle button, and login modal trigger.
- **Used By:** `src/app/layout.tsx`.
- **Dependencies:** `ThemeContext`, `AuthContext`, `AuthModal.tsx`, `ThemeToggle.tsx`, `lucide-react`.
- **Current Status:** Active & Production Ready.

---

### `<Footer />`
- **Location:** `src/components/layout/Footer.tsx`
- **Purpose:** Site-wide footer containing brand statement, navigation links, and copyright info.
- **Used By:** `src/app/layout.tsx`.
- **Dependencies:** `AuthContext`.
- **Current Status:** Active & Production Ready.

---

### `<ThemeToggle />`
- **Location:** `src/components/ThemeToggle.tsx`
- **Purpose:** Interactive button toggling between dark and light modes via `useAppTheme()`.
- **Used By:** `Navbar.tsx`.
- **Dependencies:** `ThemeContext`, `lucide-react`.
- **Current Status:** Active & Production Ready.
