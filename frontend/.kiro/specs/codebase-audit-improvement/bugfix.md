# Bugfix Requirements Document

> **Companion docs:** [design.md](./design.md) · [tasks.md](./tasks.md)

## Introduction

This document captures the full set of defects, quality gaps, and improvement requirements identified during a comprehensive audit of the Pack-Check Next.js application — a luxury hospitality operations platform featuring a 3D product scene, a multi-section marketing homepage, an auth modal, and a fully client-side hotel operations workspace (HotelOpsWorkspace).

The audit covers: dead code, duplicate assets, structural issues, performance problems, TypeScript/React warnings, responsiveness gaps, and code quality concerns. No functional behaviour or visual design intent is changed — only correctness, cleanliness, performance, and maintainability are improved.

---

## Bug Analysis

### Current Behavior (Defect)

**Unused / Dead Files**

1.1 WHEN the project is built THEN `src/components/HotelOpsWorkspace.tsx.backup` is present in the source tree as a non-TypeScript artifact with no imports, polluting the repository.

1.2 WHEN the project is built THEN `src/styles/globals.css` exists as a secondary, partially-overlapping CSS file that is never imported by `src/app/layout.tsx` or any other file, causing its token definitions to be silently ignored.

1.3 WHEN the project is built THEN `src/animation/` is an empty directory with no files, contributing dead scaffolding noise.

1.4 WHEN the project is built THEN the root-level `hotel-ops/` directory contains a completely separate, unrelated Next.js project (with its own `node_modules`, `package.json`, and default `app/`) that is never referenced by the main application, polluting the workspace.

1.5 WHEN the project is built THEN `src/app/dashboard/` is an empty directory with no `page.tsx` or content, yet the Navbar links to `/dashboard` (protected route) implying a page should exist there.

1.6 WHEN the project is built THEN `public/file.svg`, `public/globe.svg`, `public/next.svg`, `public/vercel.svg`, and `public/window.svg` are default Next.js scaffold assets never referenced in any component or page.

1.7 WHEN the project is built THEN `public/images/reference.png`, `public/images/reference_dark_theme_image.png`, and `public/images/reference_light_theme_image.png` are reference/design files with no `<img>` or `next/image` usage in any component.

1.8 WHEN the project is built THEN `gen_dark_lobby.json`, `matrix-media-1781676990998-719d6b66.png`, `next-dev.log`, and `next-dev.err.log` are root-level artefacts (AI prompt assets, dev logs) that serve no runtime purpose.

1.9 WHEN the application renders THEN the `_geist` and `_geistMono` variables in `src/app/layout.tsx` are assigned the font loader results but their `className` is never applied to the `<body>` or `<html>` element, meaning the Geist font is not actually loaded via Next.js font optimisation.

1.10 WHEN a component imports from `src/components/ui/use-mobile.tsx` THEN it gets a duplicate implementation of `useIsMobile`, because the identical hook already lives at `src/hooks/use-mobile.ts`, creating two sources of truth.

**CSS / Style Issues**

1.11 WHEN the application runs THEN `src/app/globals.css` and `src/styles/globals.css` define the same luxury CSS custom properties (`--lux-bg`, `--lux-gold`, etc.) with slightly different values, creating a divergence risk and confusion about which file is canonical.

1.12 WHEN the application runs in light mode THEN `src/app/globals.css` defines the light theme under `.light {}` but `html.light` is set via `next-themes` with `attribute="class"`, meaning the selector `.light` correctly targets child elements — however the `color-scheme` override on `html` is missing from the light variant, so OS-level scrollbar and form-control theming remains dark.

1.13 WHEN `LEDOperationalSection.tsx` renders THEN the feature list items use `rounded-xl` and `hover:bg-[var(--lux-surface)]` utility classes — deviating from the sharp zero-radius design language used across the rest of the application.

**TypeScript / React Issues**

1.14 WHEN `PackCheckModel.tsx` is compiled THEN the component prop type is typed as `any` (`...props: any`), bypassing type safety for all Three.js mesh props passed to `<primitive>`.

1.15 WHEN `ProductScene.tsx` is compiled THEN the custom `PremiumFloorMaterial` class extends `THREE.ShaderMaterial` and is registered via `extend()`, but its JSX usage is suppressed with `@ts-ignore` comments instead of a proper type declaration.

1.16 WHEN `src/app/layout.tsx` renders THEN the `Analytics` component from `@vercel/analytics/next` is conditionally rendered inside `<body>` based on `process.env.NODE_ENV`, which works at runtime but causes a React hydration mismatch warning because the server and client can render different trees.

1.17 WHEN `src/app/page.tsx` renders THEN `(window as any).lenis = lenis` and `(window as any).lenis = null` casts use untyped `any` access on `window`, which should use a typed augmentation or a `ref`.

1.18 WHEN `src/app/page.tsx` renders THEN `LEDOperationalSection` is rendered **twice** — once in the LED section and again directly after the Vision Intelligence section — causing duplicate content and duplicate DOM IDs (`id="led"`).

1.19 WHEN `src/lib/mockDb.ts` runs in the browser THEN `isDemoUser()` calls `localStorage.getItem("pack_check_user")` before checking authentication state, but it returns `true` (demo fallback) for unauthenticated visitors, causing demo seed data to appear for every new visitor who has never registered.

1.20 WHEN `AuthContext.tsx` loads THEN `DEFAULT_CONFIG_FALLBACK` is declared as a function inside the component body and called as a default state initialiser — it should be a module-level constant or `useMemo` to avoid recreation on every render.

1.21 WHEN `RegisterForm.tsx` submits THEN the "Continue with Google" button calls `login()` with a hardcoded email `"alexander.laurent@luxuryhotel.com"` and name, simulating OAuth that does not exist, which is misleading and non-functional.

1.22 WHEN `HotelOpsWorkspace.tsx` renders the Fleet table THEN the battery bar `<div>` uses a `h-px` element styled with `backgroundColor` width percentage — this is a non-semantic pattern that breaks on any container resize and should use a proper `<progress>` or flex-based bar.

**Performance Issues**

1.23 WHEN `src/app/page.tsx` mounts on an authenticated user THEN a Lenis smooth-scroll instance is created, then immediately destroyed inside the same `useEffect` (guarded by `if (isAuthenticated) return`) — but the RAF loop is started before `isAuthenticated` could flip during re-render, causing a brief scroll-engine leak.

1.24 WHEN `ProductScene.tsx` renders THEN `DayParticles` and `GoldParticles` both create `useMemo` buffers with large `Float32Array` allocations inside the component — but both are re-allocated on every mount since there is no stable identity. These should be computed once via a module-level constant or `useRef`.

1.25 WHEN the 3D scene renders in light mode THEN `DaylightHalo`, `DaylightGlow`, and `DayParticles` are all mounted unconditionally alongside their dark-mode counterparts being unmounted — the scene re-creates WebGL objects on every theme switch, which should be managed with a single themed shader or stable geometry refs.

1.26 WHEN `HotelOpsWorkspace.tsx` renders `RequestActivityPage` THEN the `rows` `useMemo` depends on `[requests, filter, search, sortDirection, sortKey]` — `requests` is a new array reference every render from `AuthContext` state, causing unnecessary recomputation even when data is unchanged.

**Responsiveness Issues**

1.27 WHEN the page renders on mobile (< 768px) THEN the hero grid `grid-cols-1 lg:grid-cols-[40%_60%]` correctly collapses, but the `hidden lg:block` 3D cart column disappears entirely with no fallback product image, leaving the hero's right half completely empty on desktop below `lg` breakpoint.

1.28 WHEN the `CartsPage` renders on mobile THEN the telemetry overlay widget (`absolute top-6 left-6`) has a fixed `max-w-[200px]` but its parent `h-[500px]` container has `overflow-hidden` — on narrow screens the overlay clips the 3D canvas in a visually broken way.

1.29 WHEN `HotelOpsWorkspace.tsx` renders on mobile THEN the Fleet table has `min-w-[1040px]` inside an `overflow-x-auto` container — this is correct but the outer workspace has no horizontal scroll protection on the sidebar, causing the sidebar to compress to near-zero width on small screens.

1.30 WHEN the `AuthModal` renders on small screens THEN `p-4 sm:p-6 md:p-10` padding plus the `max-w-4xl` modal means the modal exceeds the viewport height on screens under 700px, and there is no `max-h` + scroll applied to the modal content.

---

### Expected Behavior (Correct)

**Unused / Dead Files**

2.1 WHEN the project is built THEN `src/components/HotelOpsWorkspace.tsx.backup` SHALL be removed from the repository.

2.2 WHEN the project is built THEN `src/styles/globals.css` SHALL be removed and its unique, non-duplicate CSS tokens (amber/blue status tokens and toast overrides) SHALL be merged into `src/app/globals.css` as the single canonical stylesheet.

2.3 WHEN the project is built THEN `src/animation/` SHALL be removed as an empty directory.

2.4 WHEN the project is built THEN the `hotel-ops/` nested project directory SHALL be removed from the workspace root.

2.5 WHEN the Navbar renders THEN the `/dashboard` protected link SHALL either point to an existing route or the empty `src/app/dashboard/` directory SHALL be given a `page.tsx` that redirects authenticated users to the workspace on `/`.

2.6 WHEN the project is built THEN `public/file.svg`, `public/globe.svg`, `public/next.svg`, `public/vercel.svg`, and `public/window.svg` SHALL be removed as unreferenced scaffold assets.

2.7 WHEN the project is built THEN `public/images/reference.png`, `public/images/reference_dark_theme_image.png`, and `public/images/reference_light_theme_image.png` SHALL be removed as unreferenced design reference images.

2.8 WHEN the project is built THEN `gen_dark_lobby.json`, `matrix-media-1781676990998-719d6b66.png`, `next-dev.log`, and `next-dev.err.log` SHALL be removed from the repository root.

2.9 WHEN `src/app/layout.tsx` renders THEN the Geist font variables SHALL be applied to the `<body>` element via `${geist.variable} ${geistMono.variable}` className so Next.js font optimisation correctly injects the font.

2.10 WHEN any component needs `useIsMobile` THEN it SHALL import from `src/hooks/use-mobile.ts` as the single source of truth, and `src/components/ui/use-mobile.tsx` SHALL be removed or re-exported from the canonical hook.

**CSS / Style Issues**

2.11 WHEN the application runs THEN there SHALL be exactly one `globals.css` at `src/app/globals.css` containing all luxury design tokens, with no duplicate or shadow definition file.

2.12 WHEN the application runs in light mode THEN `html.light { color-scheme: light; }` SHALL be present so OS scrollbars, form controls, and browser UI reflect the light theme.

2.13 WHEN `LEDOperationalSection.tsx` renders THEN the feature list items SHALL use `rounded-none` and border-based hover styling consistent with the application's zero-radius design language.

**TypeScript / React Issues**

2.14 WHEN `PackCheckModel.tsx` is compiled THEN the component SHALL accept a typed props interface (e.g., `{ isReflected?: boolean } & JSX.IntrinsicElements['primitive']`) instead of `any`.

2.15 WHEN `ProductScene.tsx` is compiled THEN the custom shader material JSX elements SHALL have a proper TypeScript module augmentation in a `three-extend.d.ts` or `global.d.ts` file so `@ts-ignore` comments are no longer required.

2.16 WHEN `src/app/layout.tsx` renders THEN the `Analytics` component SHALL be rendered unconditionally (Next.js Analytics is a no-op in development) or moved to a client boundary that does not cause hydration mismatches.

2.17 WHEN `src/app/page.tsx` uses Lenis THEN `window.lenis` SHALL be typed via a `globals.d.ts` augmentation (`interface Window { lenis?: Lenis }`) instead of casting to `any`.

2.18 WHEN `src/app/page.tsx` renders THEN `LEDOperationalSection` SHALL appear exactly once — the duplicate render after the Vision Intelligence section SHALL be removed.

2.19 WHEN `src/lib/mockDb.ts` runs THEN `isDemoUser()` SHALL return `false` for unauthenticated visitors (no stored user), so that new registrations start with a clean empty state rather than receiving demo data.

2.20 WHEN `AuthContext.tsx` loads THEN `DEFAULT_CONFIG_FALLBACK` SHALL be a module-level constant object so it is not recreated on every render.

2.21 WHEN `RegisterForm.tsx` renders THEN the "Continue with Google" button SHALL be removed or replaced with a clearly-labelled "Demo Login" button that honestly represents the mock authentication behaviour.

2.22 WHEN `HotelOpsWorkspace.tsx` renders the fleet battery bar THEN it SHALL use a proper `<div>` flexbox progress pattern with `role="progressbar"` and `aria-valuenow` for accessibility, replacing the single-pixel `h-px` approach.

**Performance Issues**

2.23 WHEN `src/app/page.tsx` mounts THEN the Lenis initialisation `useEffect` SHALL guard the RAF loop startup behind the `isAuthenticated` check so no scroll engine is created for authenticated users.

2.24 WHEN `ProductScene.tsx` renders THEN particle position buffers SHALL be initialised once using `useRef` so they are not reallocated on component remounts.

2.25 WHEN the 3D scene theme changes THEN shader uniform updates SHALL be handled via `useFrame` ref mutations rather than component unmount/remount, avoiding WebGL object recreation per theme switch.

2.26 WHEN `RequestActivityPage` recomputes `rows` THEN the `useMemo` dependency on `requests` SHALL be stabilised by comparing by content (e.g., using a serialised key or `useRef` equality check) so filtering reruns only when request data actually changes.

**Responsiveness Issues**

2.27 WHEN the page renders on tablet/mobile (< `lg` breakpoint) THEN the hero section SHALL show a static product image (`public/images/hero_clean_bg.png` or a Next.js `<Image>`) as a fallback in place of the hidden 3D canvas, so the hero has balanced content at all viewport sizes.

2.28 WHEN `CartsPage` renders on mobile THEN the telemetry overlay widget SHALL be hidden on screens narrower than `sm` breakpoint (or repositioned below the 3D canvas) to prevent clipping the canvas.

2.29 WHEN `HotelOpsWorkspace.tsx` renders on mobile THEN the sidebar SHALL collapse to a top navigation bar or a hamburger-triggered drawer on screens below the `md` breakpoint.

2.30 WHEN the `AuthModal` renders on small screens THEN it SHALL have `max-h-[90vh] overflow-y-auto` applied to the modal content wrapper so the form remains scrollable and fully accessible on short viewports.

---

### Unchanged Behavior (Regression Prevention)

3.1 WHEN an authenticated user visits `/` THEN the system SHALL CONTINUE TO render `HotelOpsWorkspace` instead of the marketing homepage.

3.2 WHEN an unauthenticated user visits `/` THEN the system SHALL CONTINUE TO render the full marketing homepage with hero, RFID, LED, Vision, and Dashboard sections.

3.3 WHEN a user clicks "Login" or any protected nav item THEN the system SHALL CONTINUE TO open the `AuthModal` with role selection (Admin / Manager).

3.4 WHEN an admin logs in with valid credentials THEN the system SHALL CONTINUE TO authenticate and redirect to the workspace.

3.5 WHEN a manager logs in with a valid manager ID and password THEN the system SHALL CONTINUE TO authenticate and load the manager-scoped workspace tabs.

3.6 WHEN an admin completes the hotel setup wizard THEN the system SHALL CONTINUE TO persist the hotel config, floors, and carts to `localStorage`.

3.7 WHEN the theme toggle is clicked THEN the system SHALL CONTINUE TO switch between dark luxury and light luxury themes.

3.8 WHEN the 3D cart scene renders THEN the system SHALL CONTINUE TO display the rotating `packcheck-cart.glb` model with the correct dark/light atmospheric effects.

3.9 WHEN a manager submits a cart request THEN the system SHALL CONTINUE TO create an `OperationalRequest` record and update the cart occupancy to `OCCUPIED`.

3.10 WHEN an admin advances a cart request THEN the system SHALL CONTINUE TO transition the `actionState` from `Sent` → `In Progress` → `Completed` and update the cart occupancy accordingly.

3.11 WHEN a user navigates to `/carts` THEN the system SHALL CONTINUE TO render the Smart Cart product page with the interactive 3D model and spec sections.

3.12 WHEN a user navigates to `/about` THEN the system SHALL CONTINUE TO render the About page with philosophy pillars and mission/vision sections.

3.13 WHEN the page loads THEN Lenis smooth scroll SHALL CONTINUE TO be initialised for unauthenticated users on the marketing homepage.

3.14 WHEN the `AuthModal` is open THEN the system SHALL CONTINUE TO stop Lenis scroll and lock `body` overflow.

3.15 WHEN an admin manages managers (create, edit, disable, enable, delete, reset password) THEN all manager CRUD operations SHALL CONTINUE TO persist to `localStorage` via `mockDb`.

3.16 WHEN the application builds (`next build`) THEN it SHALL CONTINUE TO produce a successful build with zero TypeScript compilation errors.
