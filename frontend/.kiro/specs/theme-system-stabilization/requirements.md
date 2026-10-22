# Requirements Document

> **Spec:** Theme System Stabilization · See also: [Codebase Audit specs](../codebase-audit-improvement/bugfix.md)

## Introduction

This document covers the requirements for **Theme System Stabilization** of the Pack-Check luxury hospitality platform. The work spans six sequential phases: a global theme audit across all surfaces, implementation of a luxury light theme using a locked warm off-white palette, verification of theme persistence across navigation flows, visual enhancement of the existing WebGL ProductScene via shader uniform tuning, enforcement of design system consistency across all UI component types, and a final build safety pass ensuring zero TypeScript errors, hydration warnings, flickering, or runtime exceptions.

The platform must maintain a unified luxury hospitality aesthetic (Aman/Four Seasons quality level) in both dark and light modes. The existing two-layer theme architecture (next-themes + ThemeContext wrapper) and all existing business logic, authentication, data structures, API contracts, and navigation routes are frozen and must not be altered.

---

## Glossary

- **ThemeSystem**: The combined next-themes library instance and thin ThemeContext React wrapper that manage the active theme class on `<html>` and expose the current theme value to components.
- **LightTheme**: The warm off-white luxury theme activated when the `html` element carries the `.light` CSS class, defined by the locked palette: `bg #F7F4EF`, `secondary #F3EEE8`, `cards #FFFCF8`, `borders #DDD4C8`, `accent #B58B47`, `text #1A1A1A`, `muted #706B63`.
- **DarkTheme**: The existing luxury graphite/obsidian theme activated when the `html` element carries the `.dark` CSS class, using the existing `--lux-*` dark token set in `globals.css`.
- **LuxTokens**: The set of CSS custom properties prefixed `--lux-*` defined in `globals.css` for both `.dark` (default) and `.light` scopes, used as the single source of truth for all theme-aware styling.
- **ProductScene**: The React component at `src/components/ProductScene.tsx` that renders the WebGL 3D cart model using Three.js/R3F, containing the existing `PremiumFloorMaterial`, `LightFloorMaterial`, and `AmbientGlow` GLSL shader classes.
- **HotelOpsWorkspace**: The post-login dashboard shell rendered by `src/components/HotelOpsWorkspace.tsx`.
- **PreLoginSurface**: All pages and components visible before authentication, including `src/app/page.tsx`, Navbar, Footer, and any marketing sections.
- **PostLoginSurface**: All pages and components visible after authentication, including HotelOpsWorkspace, sidebar, tables, cards, modals, forms, badges, and status indicators.
- **HydrationWarning**: A React console error emitted when server-rendered HTML does not match client-rendered HTML, typically caused by theme-class mismatches between SSR and client.
- **ThemeFlicker**: A visible flash of incorrect theme styling during page load before the ThemeSystem applies the persisted theme class.

---

## Requirements

### Requirement 1 — Global Theme Audit

**User Story:** As a developer, I want a complete audit of all hardcoded color values on pre-login and post-login surfaces, so that every color reference is converted to a `--lux-*` token before themed work begins.

#### Acceptance Criteria

1. THE ThemeSystem SHALL identify every inline hardcoded hex color, `rgba()` value, and Tailwind arbitrary color class (e.g., `text-[#c7a86b]`, `bg-[#08080a]`) in `src/app/page.tsx`, `src/components/layout/Navbar.tsx`, `src/components/layout/Footer.tsx`, and all files under `src/components/` that are not inside `src/components/ui/`.
2. THE ThemeSystem SHALL identify every inline hardcoded color value in `HotelOpsWorkspace.tsx` and all components rendered exclusively within the post-login surface.
3. WHEN a hardcoded color maps to an existing `--lux-*` token, THE ThemeSystem SHALL replace the hardcoded value with the corresponding token reference.
4. IF a hardcoded color has no matching `--lux-*` token, THEN THE ThemeSystem SHALL add the required token to both the `.dark` and `.light` blocks of `globals.css` before replacing the reference.
5. THE ThemeSystem SHALL preserve all existing `--lux-*` dark token values exactly as defined in `globals.css` during the audit.

---

### Requirement 2 — Luxury Light Theme Implementation

**User Story:** As a hotel operations user, I want a warm, luxury off-white light theme, so that the platform feels as refined as an Aman or Four Seasons property in daytime environments.

#### Acceptance Criteria

1. THE ThemeSystem SHALL apply the following locked palette values exclusively to the `.light` scope in `globals.css`:
   - `--lux-bg: #F7F4EF`
   - `--lux-bg-mid: #F3EEE8`
   - `--lux-bg-card: #FFFCF8`
   - `--lux-border: #DDD4C8` (or equivalent `rgba()` with opacity ≥ 0.30)
   - `--lux-gold: #B58B47`
   - `--lux-text-primary: #1A1A1A`
   - `--lux-text-muted: #706B63`
2. WHEN the `.light` class is present on the `<html>` element, THE ThemeSystem SHALL render all PreLoginSurface backgrounds using `var(--lux-bg)` and all card backgrounds using `var(--lux-bg-card)`.
3. WHEN the `.light` class is present on the `<html>` element, THE ThemeSystem SHALL render all PostLoginSurface backgrounds, sidebars, and panels using `var(--lux-bg)` or `var(--lux-bg-mid)` as appropriate.
4. WHEN the `.light` class is present on the `<html>` element, THE ThemeSystem SHALL render all body text using `var(--lux-text-primary)` and all secondary/muted text using `var(--lux-text-muted)`.
5. WHEN the `.light` class is present on the `<html>` element, THE ThemeSystem SHALL render all gold accents, dividers, and active indicators using `var(--lux-gold)` (#B58B47).
6. THE ThemeSystem SHALL ensure that text contrast ratios in LightTheme meet WCAG AA minimums: primary text (#1A1A1A on #F7F4EF) and muted text (#706B63 on #FFFCF8).
7. WHILE LightTheme is active, THE ThemeSystem SHALL NOT render any element with a background of pure white (#FFFFFF) or pure black (#000000) as a top-level page background.
8. THE ThemeSystem SHALL ensure the `.light` theme CSS class is applied via next-themes' `ThemeProvider` attribute and is consistent with the `class` strategy already in use.

---

### Requirement 3 — Theme Persistence Verification

**User Story:** As a user, I want my chosen theme to persist across page navigation and browser refresh, so that I do not have to reselect my preferred theme on every visit.

#### Acceptance Criteria

1. WHEN a user selects a theme via the ThemeToggle component, THE ThemeSystem SHALL write the selected value (`"dark"` or `"light"`) to `localStorage` under the key managed by next-themes (default: `"theme"`).
2. WHEN the application page loads or re-renders after a navigation event, THE ThemeSystem SHALL read the persisted theme from `localStorage` and apply the corresponding CSS class to `<html>` before the first paint.
3. IF `localStorage` contains no persisted theme value, THEN THE ThemeSystem SHALL default to the `"dark"` theme.
4. WHEN server-side rendering occurs, THE ThemeSystem SHALL use `suppressHydrationWarning` on the `<html>` element and defer theme class application to the client to prevent HydrationWarnings.
5. THE ThemeSystem SHALL produce zero HydrationWarning console errors when navigating between any two routes in the application.
6. THE ThemeSystem SHALL produce zero ThemeFlicker events on cold page load for both the dark and light themes.
7. WHILE navigating between PreLoginSurface and PostLoginSurface routes, THE ThemeSystem SHALL maintain the user-selected theme without resetting to a default.

---

### Requirement 4 — ProductScene Visual Enhancement

**User Story:** As a site visitor, I want the 3D product scene to look visually richer and more luxurious in both themes, so that the hero section feels premium and matches the theme context.

#### Acceptance Criteria

1. THE ProductScene SHALL tune only the existing `PremiumFloorMaterial`, `LightFloorMaterial`, and `AmbientGlow` GLSL shader uniform values — no new shader classes, no new geometry, and no new Three.js primitives shall be added.
2. WHEN DarkTheme is active, THE ProductScene SHALL use deep obsidian-aligned floor colors (near `#08080a`), warm gold ambient lighting intensity in the range `[0.3, 0.6]`, and reflection opacity in the range `[0.15, 0.35]`.
3. WHEN LightTheme is active, THE ProductScene SHALL use warm off-white floor colors aligned to `#F7F4EF`, reduced ambient glow intensity in the range `[0.1, 0.3]`, and reduced reflection opacity in the range `[0.05, 0.20]`.
4. THE ProductScene SHALL read the active theme from ThemeContext and pass the resolved uniform values as props or refs to the existing shader material instances — no direct `document` queries for theme class inside shader logic.
5. WHEN the theme changes at runtime, THE ProductScene SHALL transition shader uniform values smoothly without a hard visual cut, completing any uniform interpolation within 600ms.
6. THE ProductScene SHALL maintain its existing Y-axis rotation behavior and camera rig settings unchanged.
7. IF shader uniform updates cause a WebGL error or console warning, THEN THE ProductScene SHALL fall back to the dark-theme uniform values and log the error.

---

### Requirement 5 — Design System Consistency

**User Story:** As a developer and designer, I want every UI component category (cards, tables, modals, forms, inputs, badges, status indicators, and navigation) to consistently use `--lux-*` tokens in both themes, so that the platform presents a unified luxury hospitality aesthetic at every touchpoint.

#### Acceptance Criteria

1. THE ThemeSystem SHALL apply `lux-card` (background `var(--lux-bg-card)`, border `1px solid var(--lux-border)`) to all card-type containers across both PreLoginSurface and PostLoginSurface.
2. THE ThemeSystem SHALL apply `lux-table-header`, `lux-table-row` styles using `--lux-*` border tokens to all data tables in HotelOpsWorkspace, ensuring row hover uses `color-mix(in srgb, var(--lux-gold) 4%, transparent)` in both themes.
3. THE ThemeSystem SHALL apply `lux-modal` (background `var(--lux-bg-mid)`, border `1px solid var(--lux-border)`) and `lux-overlay` styles to all modal dialogs.
4. THE ThemeSystem SHALL apply `lux-input` and `lux-select` styles — background `var(--lux-bg-input)`, border `var(--lux-border)`, focus border `var(--lux-gold)` — to all form inputs and select elements.
5. THE ThemeSystem SHALL render badge and status indicator components using token-based status colors: green (`var(--lux-green)`), amber (`var(--lux-amber)`), red (`var(--lux-red)`) with matching `var(--lux-*-bg)` and `var(--lux-*-border)` fill and border tokens for both themes.
6. THE ThemeSystem SHALL render the post-login sidebar navigation using `var(--lux-bg)` background, `var(--lux-text-muted)` for inactive items, `var(--lux-gold)` for the active item text and left-border indicator (3px), and `var(--lux-gold-bg)` for the active item background.
7. THE ThemeSystem SHALL render the Navbar (PreLoginSurface) using `var(--lux-header-bg)` for the background and `var(--lux-border)` for the bottom border in both themes.
8. WHEN LightTheme is active, THE ThemeSystem SHALL ensure that the `.glass-card` and `.glass-card-gold` utility classes use the light-theme overrides already defined in `globals.css` (white-based backdrop for glass-card, warm-gold tint for glass-card-gold).
9. THE ThemeSystem SHALL ensure all premium utility classes defined in `globals.css` (`.nav-button-premium`, `.metric-card-premium`, `.input-premium`, `.button-premium`, `.table-premium`, `.status-badge`, `.lux-*`) produce visually correct output in LightTheme by referencing `--lux-*` tokens rather than hardcoded dark values.

---

### Requirement 6 — Build Safety

**User Story:** As a developer, I want the final build to be free of TypeScript errors, hydration warnings, runtime errors, and theme-related flickering, so that the platform is production-deployable after each phase gate.

#### Acceptance Criteria

1. THE ThemeSystem SHALL produce zero TypeScript compiler errors (`tsc --noEmit`) after each implementation phase is complete.
2. THE ThemeSystem SHALL produce zero Next.js build errors (`next build`) after all phases are complete.
3. THE ThemeSystem SHALL produce zero React hydration mismatch warnings in the browser console on first load and on any subsequent full-page reload.
4. THE ThemeSystem SHALL produce zero ThemeFlicker events — no visible flash of incorrect colors between SSR render and client theme application — for both dark and light themes on cold load.
5. IF any component currently importing from a path that will be modified outputs a TypeScript error after the modification, THEN THE ThemeSystem SHALL resolve the error before proceeding to the next phase.
6. THE ThemeSystem SHALL not introduce any new `console.error` or `console.warn` output related to theme, CSS custom properties, or WebGL uniform assignment during normal operation.
7. WHILE the Next.js development server is running, THE ThemeSystem SHALL produce no runtime JavaScript exceptions attributable to theme token resolution or shader uniform access.
8. THE ThemeSystem SHALL not remove or alter the `suppressHydrationWarning` attribute on the `<html>` element in `src/app/layout.tsx`.
