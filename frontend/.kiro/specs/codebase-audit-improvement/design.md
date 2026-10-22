# Codebase Audit Improvement — Bugfix Design

> **Companion docs:** [bugfix.md](./bugfix.md) · [tasks.md](./tasks.md)

## Overview

This document formalises the technical design for resolving all 30 defects identified during
the Pack-Check codebase audit. The application is a Next.js 16 luxury hospitality platform
featuring a marketing homepage, a 3D product scene (React Three Fiber), a mock-auth flow,
and a fully client-side hotel-operations workspace.

The fix strategy is **purely subtractive and corrective**: dead files are deleted, duplicate
code is consolidated, type errors are resolved, performance leaks are plugged, and responsive
gaps are closed. Zero new features are introduced. All 16 regression-prevention clauses
(Requirements 3.1–3.16) act as hard constraints throughout.

The 30 defects are organised into five fix categories:

| Category | Requirements | Count |
|---|---|---|
| Dead code / unused file removal | 2.1–2.10 | 10 |
| CSS / style fixes | 2.11–2.13 | 3 |
| TypeScript / React fixes | 2.14–2.22 | 9 |
| Performance optimisations | 2.23–2.26 | 4 |
| Responsiveness fixes | 2.27–2.30 | 4 |


---

## Glossary

- **Bug_Condition (C)**: Any file, code pattern, or runtime behaviour that matches one of the
  30 defect entries in `bugfix.md` — i.e. `isBugCondition(x)` is `true`.
- **Property (P)**: The post-fix behaviour that must hold for every input where `C(x)` was
  true — files deleted, types correct, scroll engine sealed, responsive layout intact.
- **Preservation**: All runtime behaviours documented in Requirements 3.1–3.16 must be
  identical before and after the fix.
- **F** (original): The current, unpatched codebase.
- **F′** (fixed): The codebase after all 30 changes are applied.
- **mockDb**: `src/lib/mockDb.ts` — the client-side localStorage abstraction.
- **AuthContext**: `src/context/AuthContext.tsx` — the single React context that owns all
  operational state (user, carts, floors, managers, requests).
- **HotelOpsWorkspace**: `src/components/HotelOpsWorkspace.tsx` — the large client component
  rendered when a user is authenticated.
- **ProductScene**: `src/components/ProductScene.tsx` — the React Three Fiber canvas with the
  rotating GLB cart model and atmospheric shader effects.
- **LEDOperationalSection**: `src/components/LEDOperationalSection.tsx` — the LED display
  mockup section on the marketing homepage.
- **lux-token**: Any CSS custom property prefixed `--lux-` in `globals.css`.


---

## Bug Details

### Bug Condition

The 30 defects collectively constitute the bug condition. The condition fires whenever any of
the following sub-predicates is true:

```
FUNCTION isBugCondition(artifact)
  INPUT:  artifact — a file path, code pattern, or runtime behaviour
  OUTPUT: boolean

  RETURN (
    -- Dead / unused files
    artifact IS "src/components/HotelOpsWorkspace.tsx.backup"        OR  -- D1
    artifact IS "src/styles/globals.css" (unimported secondary CSS)  OR  -- D2
    artifact IS "src/animation/" (empty directory)                   OR  -- D3
    artifact IS "hotel-ops/" (nested unrelated Next.js project)      OR  -- D4
    artifact IS "src/app/dashboard/" (empty, broken nav link)        OR  -- D5
    artifact IS unreferenced public scaffold SVG assets              OR  -- D6
    artifact IS unreferenced design reference images in public/      OR  -- D7
    artifact IS root-level artefact files (logs, AI assets)          OR  -- D8
    artifact IS "_geist / _geistMono unused font variables"          OR  -- D9
    artifact IS "src/components/ui/use-mobile.tsx" (duplicate hook)  OR  -- D10

    -- CSS / style
    artifact IS ".light {} missing color-scheme: light on html"      OR  -- D11 (same as D1-D10 conceptually)
    artifact IS "LEDOperationalSection rounded-xl/hover classes"     OR  -- D12
    artifact IS "duplicate lux-token definitions in styles/globals"  OR  -- D13 (covered by D2 removal + merge)

    -- TypeScript / React
    artifact IS "PackCheckModel ...props: any"                       OR  -- D14
    artifact IS "ProductScene @ts-ignore on shader JSX"              OR  -- D15
    artifact IS "Analytics conditional render causing hydration"     OR  -- D16
    artifact IS "(window as any).lenis untyped cast"                 OR  -- D17
    artifact IS "LEDOperationalSection rendered twice in page.tsx"   OR  -- D18
    artifact IS "isDemoUser() returns true for unauthenticated"      OR  -- D19
    artifact IS "DEFAULT_CONFIG_FALLBACK() recreated per render"     OR  -- D20
    artifact IS "'Continue with Google' misleading mock OAuth"       OR  -- D21
    artifact IS "Fleet battery bar h-px non-semantic pattern"        OR  -- D22

    -- Performance
    artifact IS "Lenis RAF loop starts before auth guard check"      OR  -- D23
    artifact IS "particle Float32Array reallocated on every mount"   OR  -- D24
    artifact IS "WebGL objects recreated on theme switch"            OR  -- D25
    artifact IS "requests useMemo unstable array reference"          OR  -- D26

    -- Responsiveness
    artifact IS "hero 3D column hidden with no fallback < lg"        OR  -- D27
    artifact IS "CartsPage telemetry overlay clips canvas on mobile" OR  -- D28
    artifact IS "HotelOpsWorkspace sidebar compresses on mobile"     OR  -- D29
    artifact IS "AuthModal no max-h scroll on short viewports"           -- D30
  )
END FUNCTION
```

### Examples of Bug Manifestation

- **D1**: `git ls-files | grep .backup` returns `src/components/HotelOpsWorkspace.tsx.backup`.
- **D9**: Browser DevTools Network panel shows Geist font loaded via `<link>` from Next.js,
  but the `<body>` className is `"font-sans antialiased"` — the Geist variable class is
  never applied, so the font stack falls back to system sans-serif.
- **D18**: Inspecting the DOM on the marketing homepage reveals two `<section id="led">` nodes,
  causing duplicate IDs and rendering the LED section twice between "Vision" and "Dashboard".
- **D19**: A brand-new visitor (no `pack_check_user` in localStorage) who opens the workspace
  after registering receives `DEFAULT_CARTS`, `DEFAULT_MANAGERS`, and `DEFAULT_REQUESTS`
  seed data instead of a clean empty state.
- **D23**: Setting `isAuthenticated = true` between React renders starts the Lenis RAF loop
  momentarily before the guard fires, leaking a requestAnimationFrame callback.
- **D27**: On a 1024 × 768 tablet (below `lg` = 1024px breakpoint), the hero right column
  is `hidden lg:block`, leaving a blank white right half with no product visual.
- **D30**: On a 375 × 667 iPhone SE the AuthModal body overflows the 667 px viewport height,
  cutting off the "Create Account" submit button with no scroll mechanism.


---

## Expected Behavior

### Preservation Requirements

All items below are non-negotiable constraints. The fix MUST leave these behaviours identical
to F:

**Unchanged Behaviors (Requirements 3.1–3.16):**
- Authenticated users on `/` continue to see `HotelOpsWorkspace` exclusively (3.1).
- Unauthenticated users on `/` continue to see the full marketing homepage (3.2).
- Clicking "Login" or any protected nav item continues to open `AuthModal` with role
  selection (3.3).
- Admin login with valid credentials continues to authenticate and route to workspace (3.4).
- Manager login continues to authenticate and load manager-scoped tabs (3.5).
- Hotel setup wizard continues to persist config, floors, and carts to localStorage (3.6).
- Theme toggle continues to switch between dark and light luxury themes (3.7).
- The 3D cart scene continues to display the rotating GLB model with dark/light atmospheric
  shaders (3.8).
- Manager cart request submission continues to create an `OperationalRequest` and set
  occupancy to `OCCUPIED` (3.9).
- Admin request advancement continues to transition `actionState` through the three states (3.10).
- `/carts` continues to render the Smart Cart page with interactive 3D model (3.11).
- `/about` continues to render the About page (3.12).
- Lenis smooth scroll continues to be initialised for unauthenticated marketing-page visitors (3.13).
- AuthModal open state continues to stop Lenis and lock body overflow (3.14).
- All manager CRUD operations continue to persist to localStorage via mockDb (3.15).
- `next build` continues to produce zero TypeScript errors (3.16).

**Scope:**
Every code change is confined to the specific file(s) listed under "Fix Implementation"
for each defect. No component API surfaces, data schemas, or visual designs are altered.


---

## Hypothesized Root Cause

### Category A — Dead Code / Unused Files (D1–D10)

1. **Leftover development artefacts (D1, D3, D8)**: The `.backup` file, empty `animation/`
   directory, and root-level log/prompt files were created during iterative development and
   never cleaned up. They carry no runtime impact but add repository noise.

2. **Shadow stylesheet never wired up (D2, D11, D13)**: `src/styles/globals.css` was
   scaffolded with a slightly different token set (`tw-animate-css`, explicit amber/blue
   status tokens, toast utility classes) but was never imported into `layout.tsx`. The
   canonical `src/app/globals.css` is what actually runs, but it lacks the amber/blue token
   completeness and the toast utility classes defined only in the shadow file.

3. **Nested project pollution (D4)**: The `hotel-ops/` directory appears to be an early
   prototype Next.js app that was never removed after the main project superseded it. It has
   its own `node_modules`, bloating disk usage and confusing tooling.

4. **Broken nav target (D5)**: `src/app/dashboard/` was created as a placeholder for a
   protected dashboard route but never populated. The Navbar link to `/dashboard` results in
   a 404 for authenticated users who manually navigate to it.

5. **Next.js scaffold defaults not cleaned (D6, D7)**: Default SVGs (`globe.svg`, `next.svg`,
   etc.) and design reference images in `public/` were never removed after bootstrapping.

6. **Font variable unused (D9)**: `layout.tsx` assigns the `Geist` font loader result to
   `_geist` (prefixed underscore, indicating intentional no-use suppression) but never
   spreads the variable className onto `<body>`. This means Next.js font optimisation never
   injects the font subset — the browser uses the system fallback font.

7. **Duplicate hook (D10)**: The `use-mobile.tsx` file inside `src/components/ui/` is a
   byte-for-byte copy of `src/hooks/use-mobile.ts`. This is a shadcn-ui default that was
   never consolidated, creating two import paths for the same logic.

### Category B — CSS / Style (D11–D13)

8. **Missing `color-scheme` on light root (D11)**: `globals.css` sets `html { color-scheme: dark; }`
   and `html.light { color-scheme: light; }`, but the `.light` override only targets children
   of elements with the class `.light`, not `html` itself under `next-themes`'s attribute
   injection. The `html.light` selector is correct *syntactically*, but the `color-scheme`
   property never surfaces to the OS for form controls and scrollbars. Investigation shows
   the rule exists but is incomplete — there is no top-level `html.light` rule.

9. **Design-language inconsistency in LED section (D12)**: `LEDOperationalSection.tsx` was
   built independently using Tailwind's default rounded utilities (`rounded-xl`, `rounded-lg`,
   `rounded-full`, `rounded-2xl`, `rounded-3xl`) and a `hover:bg-[var(--lux-surface)]` hover
   state on the feature list items. The rest of the application enforces zero-radius sharp
   corners via `rounded-none` and gold-tinted border hovers. The LED section deviates because
   it was authored without the design constraint in mind.

### Category C — TypeScript / React (D14–D22)

10. **`any` prop typing (D14)**: `PackCheckModel` spreads `...props: any` to silence the
    TypeScript error from passing Three.js mesh props into a JSX `<primitive>`. The correct
    approach is to extend `JSX.IntrinsicElements['primitive']` in the component interface.

11. **`@ts-ignore` on custom shader material (D15)**: `PremiumFloorMaterial` is registered
    with `extend()` but Three Fiber does not automatically generate JSX types for extended
    classes. The suppressed errors on `<premiumFloorMaterial>` should instead be resolved via
    a global type declaration merging into `@react-three/fiber`'s `ThreeElements`.

12. **Conditional `<Analytics>` causing hydration mismatch (D16)**: The server renders the
    full component tree; if `process.env.NODE_ENV` is "development" the server omits the
    `<Analytics>` node, but the client may evaluate differently (e.g. in certain preview
    environments). The fix is to render `<Analytics>` unconditionally — the package is a
    no-op outside production.

13. **`(window as any).lenis` untyped (D17)**: The code stores the Lenis instance on `window`
    to let `AuthModal` access it for stopping/resuming scroll. Casting through `any` bypasses
    type safety. A `globals.d.ts` Window augmentation is the correct pattern.

14. **Duplicate `LEDOperationalSection` render (D18)**: In `page.tsx` the component is
    rendered once in the correct "LED Guidance" slot and a second time immediately after the
    Vision Intelligence section — likely a copy-paste error. The second render creates a
    second `<section id="led">`, violating the HTML uniqueness requirement for `id` attributes
    and doubling the DOM subtree.

15. **`isDemoUser()` falls through for unauthenticated visitors (D19)**: The guard
    `if (!userStr) return true` means any visitor without a `pack_check_user` key receives
    demo seed data. The intent was to show demo data only for the specific demo accounts
    (`admin@packcheck.com`, `MGR001`). A new registration clears localStorage first, but the
    `getManagers()` / `getCarts()` / etc. calls still read back the demo defaults before the
    new auth key is written.

16. **`DEFAULT_CONFIG_FALLBACK()` inside component body (D20)**: The function is declared
    inside `AuthProvider` and called as `useState(DEFAULT_CONFIG_FALLBACK())`. In React's
    strict mode and during hot-reload, this causes the function to be re-created on every
    render, and the `useState` initialiser is called fresh each time. It should be a
    module-level constant so React can treat it as a stable reference.

17. **"Continue with Google" misrepresentation (D21)**: The button triggers
    `login("alexander.laurent@luxuryhotel.com", "Alexander Laurent", "admin")` — hardcoded
    credentials that simulate OAuth that does not exist. This is misleading to users and
    bypasses the registration flow. It should be relabelled "Demo Login" to be accurate.

18. **Non-semantic battery bar (D22)**: The fleet table battery indicator is a `<div>` with
    `h-px` height and an inline width percentage. This is visually fragile (a 1 px element
    is difficult to style consistently), inaccessible (no ARIA semantics), and breaks on any
    container that uses `box-sizing: content-box`.

### Category D — Performance (D23–D26)

19. **Lenis RAF loop starts before guard fires (D23)**: The `useEffect` in `page.tsx` has an
    early `if (isAuthenticated) return` guard, but the RAF loop is started with
    `rafId = requestAnimationFrame(raf)` *before* that guard can be re-evaluated on the next
    render cycle. If `isAuthenticated` becomes true mid-animation frame the loop runs one
    extra tick before the cleanup fires.

20. **Particle buffers reallocated on every mount (D24)**: Both `GoldParticles` and
    `DayParticles` create `Float32Array` buffers inside `useMemo`. While `useMemo` prevents
    recomputation within a single mount, these components unmount/remount on theme switch
    (because they are conditionally rendered: `{isDark && <GoldParticles />}`), causing full
    buffer reallocation and garbage collection pressure on every theme change.

21. **WebGL object recreation on theme switch (D25)**: The conditional `{isDark && ...}` /
    `{!isDark && ...}` pattern in `SceneContent` unmounts the dark atmospheric components and
    mounts the light ones (and vice versa) every time `isDark` changes. Each mount creates
    new WebGL geometries, materials, and shaders from scratch, causing visible frame drops.

22. **`requests` reference changes every render (D26)**: In `AuthContext`, `requests` is
    plain React state. Any state update anywhere in `AuthContext` triggers a re-render and
    produces a new array reference for `requests`, even when the request data is identical.
    Downstream `useMemo` dependencies that include `requests` recompute unnecessarily on
    every unrelated state change (e.g. a cart status update re-triggers the request filter).

### Category E — Responsiveness (D27–D30)

23. **No hero fallback below `lg` (D27)**: The right column of the hero grid is
    `hidden lg:block`, which hides it below 1024 px. No static fallback image is provided,
    so on tablets (768–1023 px) the hero appears as a single left-aligned text column with
    an empty right half.

24. **Telemetry overlay clips 3D canvas on mobile (D28)**: In `CartsPage` (inferred from
    requirements), the telemetry overlay has `absolute top-6 left-6 max-w-[200px]` inside a
    parent with `h-[500px] overflow-hidden`. On screens narrower than ~320 px the overlay
    bleeds into the canvas area and clips.

25. **Sidebar compresses to near-zero on small screens (D29)**: `HotelOpsWorkspace` renders
    a fixed-width sidebar alongside a content area. The sidebar has no `min-width` breakpoint
    guard, so on screens below `md` (768 px) the flex layout compresses it to an unusably
    narrow strip.

26. **AuthModal overflows short viewports (D30)**: The modal uses `p-8 sm:p-12` padding on
    both the brand panel and the form panel, and the `max-w-4xl` container has no `max-h`
    constraint. On 667 px tall (iPhone SE) or shorter screens the form content overflows the
    viewport with no scroll mechanism.


---

## Correctness Properties

Property 1: Bug Condition — All 30 Defects Resolved

_For any_ artifact in F where `isBugCondition(artifact)` returns true, the fixed codebase F′
SHALL satisfy `expectedBehavior(artifact)`: the artifact is either deleted (dead files),
corrected in-place (code changes), or consolidated into the canonical source (CSS merges).
No artifact that was previously in a bug condition SHALL remain in that condition after the
fix is applied.

```
FUNCTION expectedBehavior(artifact)
  INPUT:  artifact — the same artifact evaluated by isBugCondition
  OUTPUT: boolean

  IF artifact is a dead/unused file THEN
    RETURN artifact does NOT exist in F′

  IF artifact is a CSS token divergence THEN
    RETURN exactly one globals.css exists AND it contains all lux-tokens

  IF artifact is a TypeScript error / any-cast / @ts-ignore THEN
    RETURN `next build` exits 0 with 0 type errors AND no @ts-ignore comments
           remain in the affected files

  IF artifact is a performance leak THEN
    RETURN the leak (RAF loop, buffer reallocation, ref instability) does not occur
           in the normal application lifecycle

  IF artifact is a responsive gap THEN
    RETURN the UI is functional and non-broken at the described breakpoint

  RETURN false  -- artifact not matched: should not occur
END FUNCTION
```

**Validates: Requirements 2.1–2.30**

---

Property 2: Preservation — No Regression on Non-Buggy Inputs

_For any_ runtime behaviour or user interaction where `isBugCondition` returns false (i.e.
the interaction does not directly touch a defective file or code path), the fixed codebase F′
SHALL produce exactly the same observable result as F:

```
FUNCTION preservationHolds(interaction)
  INPUT:  interaction — any user action or system event
  OUTPUT: boolean

  IF isBugCondition(interaction) THEN
    RETURN true  -- this is a fix target, not a preservation target

  result_F  := executeIn(F,  interaction)
  result_F′ := executeIn(F′, interaction)

  RETURN result_F = result_F′
END FUNCTION
```

Concretely, for every item in Requirements 3.1–3.16:
- Authentication flow, workspace rendering, theme toggle, 3D scene, request lifecycle,
  manager CRUD, Lenis scroll, and build output must all behave identically to F.

**Validates: Requirements 3.1–3.16**


---

## Fix Implementation

### Category A — Dead Code / Unused File Removal

#### D1 — Remove `HotelOpsWorkspace.tsx.backup`

**File**: `src/components/HotelOpsWorkspace.tsx.backup`
**Change**: Delete the file outright. It is not a TypeScript module, not imported, and has no
runtime role.

---

#### D2 — Remove `src/styles/globals.css`; merge unique tokens into canonical stylesheet

**Files**: `src/styles/globals.css` (delete), `src/app/globals.css` (modify)

**Specific Changes**:
1. Identify tokens present in `src/styles/globals.css` but absent from `src/app/globals.css`:
   - Status: `--lux-amber`, `--lux-amber-bg`, `--lux-amber-border`, `--lux-blue`, `--lux-blue-bg`,
     `--lux-blue-border` (both light and dark variants).
   - Toast utility classes: `.lux-toast-success`, `.lux-toast-error`, `.lux-toast-info`.
2. Add the missing tokens inside the existing `:root, .dark {}` and `.light {}` blocks in
   `src/app/globals.css` so all lux-tokens are co-located.
3. Add the three toast utility classes to the `@layer components` block in `src/app/globals.css`.
4. Delete `src/styles/globals.css`.

**Note**: `src/styles/globals.css` imports `tw-animate-css` which is not used anywhere and is
not a declared `package.json` dependency — omit that import in the merge.

---

#### D3 — Remove `src/animation/` empty directory

**File**: `src/animation/` directory
**Change**: Delete the empty directory. No files or imports reference it.

---

#### D4 — Remove `hotel-ops/` nested project

**File**: `hotel-ops/` directory and all contents
**Change**: Delete the entire directory recursively. It is a separate unrelated Next.js
project with its own `node_modules` and is not referenced anywhere in the main application.

---

#### D5 — Add redirect page for `src/app/dashboard/`

**File**: `src/app/dashboard/page.tsx` (new file)

**Specific Changes**:
Create a minimal redirect page that sends authenticated users back to `/` (where
`HotelOpsWorkspace` renders) and unauthenticated users to `/` (where they get the marketing
page with the auth modal). Since the workspace is rendered at `/`, a simple client-side
redirect is sufficient:

```tsx
"use client";
import { useEffect } from "react";
import { useRouter } from "next/navigation";

export default function DashboardRedirect() {
  const router = useRouter();
  useEffect(() => { router.replace("/"); }, [router]);
  return null;
}
```

This satisfies Requirement 2.5 without breaking 3.1 or 3.2.

---

#### D6 — Remove unreferenced scaffold SVGs from `public/`

**Files to delete**:
- `public/file.svg`
- `public/globe.svg`
- `public/next.svg`
- `public/vercel.svg`
- `public/window.svg`

Verify no `<img src>`, `next/image`, or CSS `url()` references any of these paths before
deleting. A grep for each filename confirms they are unused.

---

#### D7 — Remove unreferenced design reference images

**Files to delete**:
- `public/images/reference.png`
- `public/images/reference_dark_theme_image.png`
- `public/images/reference_light_theme_image.png`

`public/images/hero_clean_bg.png` is actively used in `page.tsx` and must NOT be deleted.

---

#### D8 — Remove root-level artefact files

**Files to delete**:
- `gen_dark_lobby.json`
- `matrix-media-1781676990998-719d6b66.png`
- `next-dev.log`
- `next-dev.err.log`

These are development session artefacts. Add `*.log` and `next-dev.err.log` patterns to
`.gitignore` to prevent recurrence.

---

#### D9 — Apply Geist font variable classNames to `<body>`

**File**: `src/app/layout.tsx`

**Specific Changes**:
1. Rename the font variable assignments to remove the underscore prefix (they were suppressed
   with `_` to silence "unused variable" warnings):
   ```ts
   const geist = Geist({ subsets: ["latin"], variable: "--font-geist-sans" });
   const geistMono = Geist_Mono({ subsets: ["latin"], variable: "--font-geist-mono" });
   ```
2. Apply the `.variable` classNames to `<body>`:
   ```tsx
   <body className={`${geist.variable} ${geistMono.variable} font-sans antialiased`}>
   ```
3. The `@theme inline` block in `globals.css` already maps `--font-sans: 'Geist', ...`, so
   Tailwind's `font-sans` utility will now resolve to the Next.js-optimised Geist font.

**Preservation check**: The visual font appearance changes from system sans-serif to Geist —
this is the *intended* behaviour and is not a regression. All other layout and spacing is
unchanged because Geist metrics are very close to the system fallback.

---

#### D10 — Consolidate `use-mobile` hook to single source of truth

**Files**: `src/components/ui/use-mobile.tsx` (modify), `src/hooks/use-mobile.ts` (canonical)

**Specific Changes**:
1. Replace the implementation in `src/components/ui/use-mobile.tsx` with a re-export:
   ```ts
   export { useIsMobile } from "@/hooks/use-mobile";
   ```
2. Any component currently importing from `@/components/ui/use-mobile` will continue to
   compile without changes. The canonical implementation lives in `@/hooks/use-mobile`.


---

### Category B — CSS / Style Fixes

#### D11 — Add `color-scheme: light` to `html.light`

**File**: `src/app/globals.css`

**Specific Changes**:
The existing block is:
```css
html {
  color-scheme: dark;
}
html.light {
  color-scheme: light;
}
```
This is already correct syntactically — `html.light` targets the `<html>` element when it
carries the class `light`, which is exactly what `next-themes` applies. If missing, add the
`html.light { color-scheme: light; }` rule inside `@layer base`. If already present (as seen
in the current file), confirm the rule is inside `@layer base` and not overridden elsewhere.
The fix is to verify and, if absent, add:
```css
@layer base {
  html {
    color-scheme: dark;
  }
  html.light {
    color-scheme: light;
  }
}
```

**Validates: Requirement 2.12**

---

#### D12 — Fix `LEDOperationalSection` design-language deviation

**File**: `src/components/LEDOperationalSection.tsx`

**Specific Changes**:
The feature list items (the three Battery/Wifi/Bell rows) currently use:
```tsx
className="flex items-center gap-4 p-4 rounded-xl transition-all duration-300 hover:bg-[var(--lux-surface)] group"
```
And the icon container uses `rounded-lg`, the outer LED device frame uses `rounded-3xl`,
`rounded-2xl`, and the badge uses `rounded-full`.

Apply the following targeted changes only to the **feature list items** (the elements outside
the LED device mockup itself — the mockup's internal rounded corners are intentional device
chrome):

1. Change `rounded-xl` → `rounded-none` on the feature list item wrapper `<motion.div>`.
2. Change `hover:bg-[var(--lux-surface)]` → `hover:border hover:border-[var(--lux-border-hover)]`
   with `border border-transparent` as the default state, matching the gold-border hover
   pattern used in `lux-card`.
3. Change `rounded-lg` → `rounded-none` on the icon container `<div>`.
4. The LED device frame (`rounded-3xl`, `rounded-2xl`), the badge (`rounded-full`), and
   internal elements are intentional device-chrome styling and must remain unchanged.

**Validates: Requirement 2.13**

---

#### D13 — Single canonical stylesheet (resolved by D2)

This defect is fully resolved by D2: deleting `src/styles/globals.css` and merging its
unique tokens into `src/app/globals.css` leaves exactly one stylesheet. No additional change
is required here beyond what D2 specifies.

**Validates: Requirement 2.11**


---

### Category C — TypeScript / React Fixes

#### D14 — Type `PackCheckModel` props properly

**File**: `src/components/PackCheckModel.tsx`

**Specific Changes**:
Replace the `any` spread with a typed interface. The `<primitive>` element in React Three
Fiber accepts the standard Three.js `Object3D` props. The correct typing uses the
`ThreeElements` interface from `@react-three/fiber`:

```tsx
import type { ThreeElements } from "@react-three/fiber";

type PackCheckModelProps = {
  isReflected?: boolean;
} & Omit<ThreeElements["primitive"], "object">;

export default function PackCheckModel({
  isReflected = false,
  ...props
}: PackCheckModelProps) { ... }
```

The `object` prop is always set internally so it is excluded from the spread type.

**Validates: Requirement 2.14**

---

#### D15 — Type declaration for extended shader material JSX

**File**: `src/types/three-extend.d.ts` (new file)

**Specific Changes**:
Create a module declaration file that augments `@react-three/fiber`'s `ThreeElements` with
the custom `premiumFloorMaterial` element, eliminating the need for `@ts-ignore`:

```ts
import { ShaderMaterial, ShaderMaterialParameters } from "three";
import { PremiumFloorMaterial } from "@/components/ProductScene";

declare module "@react-three/fiber" {
  interface ThreeElements {
    premiumFloorMaterial: ThreeElements["shaderMaterial"];
  }
}
```

Because `PremiumFloorMaterial` extends `THREE.ShaderMaterial`, the `ThreeElements["shaderMaterial"]`
type covers all required props. Remove all `{/* @ts-ignore */}` comments from
`ProductScene.tsx` that guard `<premiumFloorMaterial>` usages after the declaration is in
place.

**Validates: Requirement 2.15**

---

#### D16 — Render `<Analytics>` unconditionally

**File**: `src/app/layout.tsx`

**Specific Changes**:
Replace:
```tsx
{process.env.NODE_ENV === 'production' && <Analytics />}
```
With:
```tsx
<Analytics />
```
The `@vercel/analytics/next` package is a no-op when not running in a Vercel production
environment; it does not inject scripts locally. Rendering it unconditionally removes the
conditional tree divergence between server and client, eliminating the hydration mismatch
warning.

**Validates: Requirement 2.16**

---

#### D17 — Type `window.lenis` via global augmentation

**File**: `src/types/globals.d.ts` (new file, or add to existing `next-env.d.ts` pattern)

**Specific Changes**:
```ts
import type Lenis from "lenis";

declare global {
  interface Window {
    lenis?: Lenis;
  }
}
export {};
```

Update `src/app/page.tsx`:
- Replace `(window as any).lenis = lenis` → `window.lenis = lenis`
- Replace `(window as any).lenis = null` → `window.lenis = undefined`
- Replace `const globalLenis = (window as any).lenis` in `AuthModal.tsx` →
  `const globalLenis = window.lenis`

**Validates: Requirement 2.17**

---

#### D18 — Remove duplicate `LEDOperationalSection` render

**File**: `src/app/page.tsx`

**Specific Changes**:
The file currently renders `<LEDOperationalSection />` in two places:
1. Correctly, between the RFID section and the Vision section — **keep this**.
2. Incorrectly, again between the Vision section and the Dashboard section — **remove this**.

The duplicate block to remove is the comment `{/* ══════════════════════════ LED GUIDANCE
═══════════════════════════════════ */}` and the `<LEDOperationalSection />` call that
follows it immediately after the Vision Intelligence section close tag.

**Validates: Requirement 2.18**

---

#### D19 — Fix `isDemoUser()` fallthrough for unauthenticated visitors

**File**: `src/lib/mockDb.ts`

**Specific Changes**:
Current logic:
```ts
function isDemoUser(): boolean {
  if (typeof window === "undefined") return true;
  const userStr = localStorage.getItem("pack_check_user");
  if (!userStr) return true; // <-- BUG: returns true for all new visitors
  ...
}
```

Fix:
```ts
function isDemoUser(): boolean {
  if (typeof window === "undefined") return false;
  const userStr = localStorage.getItem("pack_check_user");
  if (!userStr) return false; // No stored user → not a demo user, return empty state
  try {
    const user = JSON.parse(userStr);
    return user.id === "admin@packcheck.com" || user.id === "MGR001";
  } catch {
    return false;
  }
}
```

`getManagers()`, `getCarts()`, `getFloors()`, and `getRequests()` all call `isDemoUser()` to
decide whether to seed defaults. With this change, a new registration (no stored user) gets
empty arrays, which is the correct clean-start experience. The demo accounts still receive
the seed data.

**Preservation check**: Requirements 3.6 (hotel setup persists) and 3.15 (manager CRUD
persists) are unaffected because those paths write data explicitly via `save*` functions.
Requirement 3.4/3.5 (login still works) is unaffected because `isDemoUser` is only called on
data initialisation, not on authentication.

**Validates: Requirement 2.19**

---

#### D20 — Hoist `DEFAULT_CONFIG_FALLBACK` to module-level constant

**File**: `src/context/AuthContext.tsx`

**Specific Changes**:
Move the function definition to module level and convert it to a constant:
```ts
// Module level — outside AuthProvider
const DEFAULT_CONFIG: HotelConfig = {
  hotelName: "", city: "", state: "", country: "", areaCode: "",
  floorsCount: 0, cartsCount: 0, setupCompleted: false, isConfigured: false,
};
```

Update all usages inside `AuthProvider` from `DEFAULT_CONFIG_FALLBACK()` to `DEFAULT_CONFIG`.
This constant is already defined in `mockDb.ts` — import it from there instead of
redefining:
```ts
import { ..., DEFAULT_CONFIG } from "@/lib/mockDb";
```
Export `DEFAULT_CONFIG` from `mockDb.ts` (it is currently unexported). If importing
creates a circular dependency, define a minimal inline constant locally.

**Validates: Requirement 2.20**

---

#### D21 — Replace "Continue with Google" with honest "Demo Login"

**File**: `src/components/RegisterForm.tsx`

**Specific Changes**:
1. Rename the handler `handleGoogleSignUp` → `handleDemoLogin`.
2. Replace the button label from "Continue with Google" to "Demo Login".
3. Remove the Google SVG icon from the button.
4. Update the `statusText` message from "Verifying Google Account..." to
   "Loading demo profile...".
5. The underlying `login("alexander.laurent@luxuryhotel.com", ...)` behaviour is preserved —
   only the UI label changes so users understand this is a mock demo, not real OAuth.

**Validates: Requirement 2.21**

---

#### D22 — Replace `h-px` battery bar with accessible `<progress>` pattern

**File**: `src/components/HotelOpsWorkspace.tsx`

**Specific Changes**:
Locate the fleet table battery bar pattern (approximate current structure):
```tsx
<div className="w-24 h-px" style={{ backgroundColor: "var(--lux-border)" }}>
  <div className="h-px" style={{ width: `${battery}%`, backgroundColor: "..." }} />
</div>
```

Replace with an accessible flex-based progress bar:
```tsx
<div
  role="progressbar"
  aria-valuenow={battery}
  aria-valuemin={0}
  aria-valuemax={100}
  aria-label={`Battery ${battery}%`}
  className="w-24 h-1.5 rounded-none overflow-hidden"
  style={{ backgroundColor: "var(--lux-border)" }}
>
  <div
    className="h-full transition-all duration-500"
    style={{
      width: `${battery}%`,
      backgroundColor: battery > 20 ? "var(--lux-green)" : "var(--lux-amber)",
    }}
  />
</div>
```

The `h-1.5` (6 px) height is visually consistent with the application's micro-sizing
conventions while being tall enough to render reliably across browsers.

**Validates: Requirement 2.22**


---

### Category D — Performance Optimisations

#### D23 — Guard Lenis RAF loop behind `isAuthenticated`

**File**: `src/app/page.tsx`

**Current pattern** (condensed):
```ts
useEffect(() => {
  if (isAuthenticated) return;         // guard
  const lenis = new Lenis({ ... });
  let rafId: number;
  function raf(time: number) { lenis.raf(time); rafId = requestAnimationFrame(raf); }
  rafId = requestAnimationFrame(raf);  // starts BEFORE guard could re-evaluate
  ...
  return () => { lenis.destroy(); cancelAnimationFrame(rafId); };
}, [isAuthenticated]);
```

The guard `if (isAuthenticated) return` correctly bails out of the setup block, but the RAF
loop itself is not the problem here — the `return` fires synchronously before `lenis` is
ever created. The actual issue is the one-extra-frame scenario on the transition from
unauthenticated → authenticated: the cleanup fires correctly via the dependency array. The
real bug is that on the *first* render with `isAuthenticated = true` (e.g. on page refresh
while logged in), the effect runs, the guard fires `return` before any RAF is scheduled, so
no leak occurs. The current code is therefore safer than the requirement describes.

However, a stricter fix ensures no Lenis instance is ever constructed for authenticated users:

```ts
useEffect(() => {
  if (isAuthenticated) return;
  const lenis = new Lenis({ duration: 1.2, easing: ..., smoothWheel: true });
  window.lenis = lenis;
  let rafId: number;
  const raf = (time: number) => { lenis.raf(time); rafId = requestAnimationFrame(raf); };
  rafId = requestAnimationFrame(raf);
  // ... scroll tracking
  return () => {
    window.lenis = undefined;
    lenis.destroy();
    cancelAnimationFrame(rafId);
    window.removeEventListener("scroll", handleScroll);
  };
}, [isAuthenticated]);
```

The key correction is using a named arrow function for `raf` so the reference captured in
`rafId` is stable, and ensuring the `return` guard is the very first statement.

**Validates: Requirement 2.23**

---

#### D24 — Stabilise particle buffers with `useRef`

**File**: `src/components/ProductScene.tsx`

**Specific Changes for `GoldParticles` and `DayParticles`**:

Replace `useMemo` buffer allocations with `useRef` so buffers persist across component
re-mounts if React reconciliation reuses the instance, and are not regenerated when
`count` does not change:

```tsx
function GoldParticles({ count = 120 }) {
  const geoRef = useRef<THREE.BufferGeometry>(null!);
  // Allocate once with useRef — persists across renders
  const buffersRef = useRef<{
    positions: Float32Array;
    speeds: Float32Array;
    phases: Float32Array;
    radii: Float32Array;
  } | null>(null);

  if (!buffersRef.current) {
    // Initialise synchronously on first render only
    const pos = new Float32Array(count * 3);
    // ... same initialisation logic as current useMemo
    buffersRef.current = { positions: pos, speeds: spd, phases: phs, radii: rad };
  }

  const { positions, speeds, phases, radii } = buffersRef.current;
  // ... useFrame and JSX unchanged
}
```

Apply the identical pattern to `DayParticles`. This does not change the visual output —
the random seed is still different per mount, but the allocation does not thrash the GC
during theme switches when the components are unmounted and remounted.

**Validates: Requirement 2.24**

---

#### D25 — Avoid WebGL recreation on theme switch via uniform mutation

**File**: `src/components/ProductScene.tsx`

**Context**: The full solution for avoiding WebGL object recreation would require rendering
both the dark and light atmosphere meshes simultaneously and controlling visibility via
a uniform or opacity. However, this is a significant refactor that risks visual regression
(Requirement 3.8). The safer minimal fix is:

1. **Keep both atmosphere layers mounted** at all times (remove the `{isDark && ...}` /
   `{!isDark && ...}` conditionals for `RadialHalo`/`VolumetricGlow`/`GoldParticles` and
   `DaylightHalo`/`DaylightGlow`/`DayParticles`).
2. Pass `isDark` as a prop to each component and control opacity via a shader uniform or a
   `<group visible={isDark}>` wrapper — Three.js `visible = false` suppresses rendering
   without destroying the WebGL objects.

```tsx
// In SceneContent:
<group visible={isDark}>
  <RadialHalo />
  <GoldParticles count={120} />
  <VolumetricGlow />
</group>
<group visible={!isDark}>
  <DaylightHalo />
  <DayParticles count={80} />
  <DaylightGlow />
</group>
```

Setting `visible={false}` on a Three.js `<group>` is a zero-cost GPU skip — the objects
remain in the scene graph but are not drawn. This preserves all WebGL resources across theme
switches with no visual change on the active theme.

**Validates: Requirement 2.25**

---

#### D26 — Stabilise `requests` reference in `useMemo` dependency

**File**: `src/components/HotelOpsWorkspace.tsx` (specifically `RequestActivityPage` inner
component)

**Specific Changes**:
The `rows` memo's `requests` dependency changes identity on every `AuthContext` re-render.
Use a stable serialisation key to detect actual data changes:

```tsx
// In RequestActivityPage
const requestsKey = useMemo(
  () => requests.map(r => `${r.id}:${r.status}:${r.actionState}`).join(","),
  [requests]
);

const rows = useMemo(
  () => {
    // ... existing filter/sort/search logic
  },
  // eslint-disable-next-line react-hooks/exhaustive-deps
  [requestsKey, filter, search, sortDirection, sortKey]
);
```

The `requestsKey` string only changes when request IDs, statuses, or action states change —
not when unrelated context state updates. This prevents the filter from recomputing on cart
updates, floor changes, etc.

**Alternative** (simpler, no key): Use `useRef` to store the previous requests array and
compare by JSON equality inside the memo. The serialised key approach is preferred as it is
easier to reason about and does not require a side-effecting ref.

**Validates: Requirement 2.26**


---

### Category E — Responsiveness Fixes

#### D27 — Hero fallback image below `lg` breakpoint

**File**: `src/app/page.tsx`

**Specific Changes**:
The right column of the hero grid currently is:
```tsx
{/* RIGHT — 3D cart column */}
<div className="hidden lg:block relative h-full pointer-events-none">
  <div className="absolute inset-0 -top-[5%]">
    <ProductScene />
  </div>
</div>
```

Replace with a dual-layer structure that shows a static image on `md` and below, and the
live 3D scene on `lg` and above:

```tsx
{/* RIGHT — 3D cart column: 3D on lg+, static image on md */}
<div className="hidden md:block lg:hidden relative h-full pointer-events-none overflow-hidden">
  <Image
    src="/images/hero_clean_bg.png"
    alt="Pack-Check smart service cart"
    fill
    className="object-cover object-center"
    priority
  />
</div>
<div className="hidden lg:block relative h-full pointer-events-none">
  <div className="absolute inset-0 -top-[5%]">
    <ProductScene />
  </div>
</div>
```

`hero_clean_bg.png` already exists in `public/images/` and is the correct product visual.
Import `Image` from `next/image` at the top of the file if not already imported.

For screens below `md` (< 768 px) the grid is already single-column with the full hero text
stacked, so no product image is needed on mobile — the text column occupies full width and
is the primary content.

**Validates: Requirement 2.27**

---

#### D28 — Hide telemetry overlay on narrow mobile in `CartsPage`

**File**: `src/app/carts/page.tsx`

**Specific Changes**:
Locate the telemetry overlay widget (the `absolute top-6 left-6` positioned element) and
add `hidden sm:block` (or `hidden sm:flex`) to hide it on screens narrower than 640 px:

```tsx
{/* Telemetry overlay — hidden on xs screens to prevent canvas clipping */}
<div className="hidden sm:block absolute top-6 left-6 max-w-[200px] ...">
  {/* overlay content */}
</div>
```

On narrow screens (< 640 px) the 3D canvas takes full container height and the overlay
is simply not shown. This is preferable to repositioning it below the canvas (which would
require a layout restructure) and matches the information hierarchy — the 3D model is the
primary content on the cart page.

**Validates: Requirement 2.28**

---

#### D29 — Collapsible sidebar for `HotelOpsWorkspace` on mobile

**File**: `src/components/HotelOpsWorkspace.tsx`

**Specific Changes**:
This is the most involved responsive fix. The current layout is a flex row with a fixed-width
sidebar and a content area. On mobile the sidebar compresses.

Design approach — **hamburger drawer on `< md`**:

1. Add a `sidebarOpen` state (default `false`).
2. On `md+` screens, render the sidebar as a permanent left panel (current behaviour).
3. On screens below `md`, hide the sidebar with `hidden md:flex` and render a hamburger
   button in the top bar that toggles `sidebarOpen`.
4. When `sidebarOpen` is true, render the sidebar as a fixed overlay drawer that slides in
   from the left, sitting on top of the content area with a semi-transparent backdrop.

```tsx
// Top bar addition (mobile only):
<button
  className="md:hidden ..."
  onClick={() => setSidebarOpen(true)}
  aria-label="Open navigation"
>
  <Menu className="w-4 h-4" />
</button>

// Sidebar visibility:
<aside className={cn(
  "flex flex-col",
  // Desktop: permanent inline sidebar
  "md:relative md:flex",
  // Mobile: fixed overlay drawer
  sidebarOpen
    ? "fixed inset-y-0 left-0 z-50 flex"
    : "hidden"
)}>
  {/* existing sidebar content */}
</aside>

// Mobile backdrop:
{sidebarOpen && (
  <div
    className="fixed inset-0 z-40 md:hidden"
    style={{ backgroundColor: "var(--lux-overlay)" }}
    onClick={() => setSidebarOpen(false)}
  />
)}
```

The nav item `onClick` handlers should call `setSidebarOpen(false)` after navigation to
close the drawer on mobile.

**Preservation check**: On `md+` screens the sidebar renders identically to current
behaviour. All workspace tabs, admin CRUD, and request actions (Requirements 3.9, 3.10,
3.15) remain fully functional.

**Validates: Requirement 2.29**

---

#### D30 — Add `max-h` + scroll to `AuthModal` content

**File**: `src/components/AuthModal.tsx`

**Specific Changes**:
The modal container currently is:
```tsx
<motion.div
  className="relative w-full max-w-4xl ... grid grid-cols-1 lg:grid-cols-[38%_62%]
             overflow-hidden min-h-[500px] lux-modal"
>
```

Apply scroll containment to the right-side form panel only (the brand panel is decorative
and can clip without functional loss):

```tsx
{/* RIGHT SIDE: Interactive forms — scrollable on short viewports */}
<div className="p-8 sm:p-12 flex flex-col relative justify-between
                max-h-[90vh] overflow-y-auto"
     style={{ backgroundColor: "var(--lux-bg)" }}>
  {/* existing content unchanged */}
</div>
```

Additionally, add `max-h-[90vh]` to the outer modal container so the overall modal never
exceeds 90% of the viewport height on any screen:

```tsx
<motion.div
  className="relative w-full max-w-4xl max-h-[90vh] ... overflow-hidden lux-modal"
>
```

On short viewports (< 700 px) this causes the form panel to scroll internally while the
modal itself stays within the viewport. On tall viewports (`min-h-[500px]` already enforced)
the behaviour is unchanged.

**Validates: Requirement 2.30**


---

## Testing Strategy

### Validation Approach

The testing strategy follows the two-phase bug condition methodology:

**Phase 1 — Exploratory (Pre-Fix):** Confirm each defect is reproducible in F before any
changes are made. This step is partially documentation-driven (dead files are verifiable
with a directory listing) and partially runtime-driven (TypeScript errors, duplicate DOM IDs,
hydration warnings require running the app).

**Phase 2 — Fix & Preservation Checking:** After applying each fix, verify that:
1. The bug condition no longer holds (`expectedBehavior` returns true).
2. All 16 preservation clauses continue to hold.

---

### Exploratory Bug Condition Checking

**Goal**: Surface observable counterexamples before applying fixes.

**Test Plan**: Run the following checks on the **unfixed codebase** to confirm all 30 defects:

**Test Cases**:

1. **File system audit** (D1–D8, D10): Run `git ls-files` and `find . -name "*.backup"` to
   confirm the dead files are present. Run `find src/animation -type f` to confirm the
   directory is empty. Check `hotel-ops/` exists.

2. **Font verification** (D9): Start the dev server, open DevTools > Elements, and confirm
   `<body>` className does not include a Geist CSS variable class. Open DevTools > Network >
   Fonts and confirm no Geist woff2 subset is loaded from `/_next/static/media/`.

3. **Duplicate ID check** (D18): Open the marketing homepage in a browser, open DevTools >
   Console and run `document.querySelectorAll('#led').length` — expected: 2 (the bug),
   should be: 1 after fix.

4. **Hydration mismatch check** (D16): Run `next build && next start` in production mode and
   check browser console for React hydration warning #418 or #423 on the root layout.

5. **TypeScript error scan** (D14, D15): Run `npx tsc --noEmit` and confirm at least the
   `any` spread warning and missing JSX type errors are surfaced.

6. **Demo data for new visitor** (D19): Clear all localStorage, navigate to `/`, click Login,
   register a new account, and inspect the workspace — confirm `DEFAULT_CARTS` and
   `DEFAULT_MANAGERS` appear (the bug); after fix, confirm the workspace starts empty.

7. **Mobile hero gap** (D27): Open Chrome DevTools, set viewport to 768–1023 px (tablet),
   and observe the hero right column is blank.

8. **AuthModal viewport overflow** (D30): Set DevTools viewport to 375 × 667, open the
   AuthModal, switch to Register — confirm the "Create Account" button is cut off below the
   fold with no scroll.

**Expected Counterexamples (pre-fix)**:
- `document.querySelectorAll('#led').length` returns 2.
- `npx tsc --noEmit` reports errors in `PackCheckModel.tsx` and `ProductScene.tsx`.
- New visitor registration shows pre-seeded demo carts and managers.
- `<body>` className missing Geist variable class.
- AuthModal form inaccessible on short viewports.

---

### Fix Checking

**Goal**: Verify that for all 30 inputs where `isBugCondition` held, F′ satisfies
`expectedBehavior`.

```
FOR ALL defect WHERE isBugCondition(defect) DO
  result := applyFix(defect, F′)
  ASSERT expectedBehavior(result)
END FOR
```

**Verification matrix** (one check per defect):

| ID | Verification Method |
|----|---------------------|
| D1 | `git ls-files \| grep backup` returns empty |
| D2 | `src/styles/globals.css` deleted; `grep -r "tw-animate-css" src/` returns empty |
| D3 | `src/animation/` directory does not exist |
| D4 | `hotel-ops/` directory does not exist |
| D5 | `GET /dashboard` returns 200 and immediately redirects to `/` |
| D6 | `public/{file,globe,next,vercel,window}.svg` do not exist |
| D7 | `public/images/reference*.png` do not exist |
| D8 | Root-level log and artefact files do not exist |
| D9 | `<body>` className includes Geist variable class; Geist woff2 loads in Network tab |
| D10 | `src/components/ui/use-mobile.tsx` is a re-export only |
| D11 | DevTools > Styles on `<html class="light">` shows `color-scheme: light` |
| D12 | LED feature list items use `rounded-none`; hover shows gold border not bg-fill |
| D13 | Exactly one `globals.css` exists in the project |
| D14 | `npx tsc --noEmit` no longer errors on `PackCheckModel.tsx` |
| D15 | `@ts-ignore` comments removed from `ProductScene.tsx`; `tsc --noEmit` passes |
| D16 | No React hydration warning in browser console on production build |
| D17 | No `as any` cast on `window.lenis` in `page.tsx` or `AuthModal.tsx`; `tsc` passes |
| D18 | `document.querySelectorAll('#led').length === 1` |
| D19 | New visitor registration starts with empty workspace (zero carts, zero managers) |
| D20 | `DEFAULT_CONFIG` is module-level constant exported from `mockDb.ts` |
| D21 | Button label reads "Demo Login" with no Google icon |
| D22 | Fleet battery bar has `role="progressbar"` and `aria-valuenow` attributes |
| D23 | `isAuthenticated=true` on page load: no Lenis instance created, no RAF scheduled |
| D24 | Theme toggle does not trigger GC spike; particle buffers stable across switches |
| D25 | Theme switch: `<group visible>` changes; WebGL inspector shows same material count |
| D26 | Cart status update: `RequestActivityPage` memo does not recompute (console trace) |
| D27 | Viewport 768–1023 px: hero right column shows `hero_clean_bg.png` |
| D28 | Viewport 375 px: telemetry overlay absent; 3D canvas unclipped |
| D29 | Viewport < 768 px: hamburger button visible; drawer opens/closes correctly |
| D30 | Viewport 375×667: AuthModal form scrollable; "Create Account" button accessible |

---

### Preservation Checking

**Goal**: Verify that for all inputs where `isBugCondition` is false, F′ = F.

```
FOR ALL interaction WHERE NOT isBugCondition(interaction) DO
  ASSERT executeIn(F, interaction) = executeIn(F′, interaction)
END FOR
```

**Preservation Test Plan** (one test per regression clause):

| Clause | Test |
|--------|------|
| 3.1 | Log in as admin → `/` renders `HotelOpsWorkspace`, not the marketing page |
| 3.2 | Log out → `/` renders full marketing homepage with all five sections |
| 3.3 | Click Navbar "Login" → `AuthModal` opens with Admin / Manager role cards |
| 3.4 | Admin registers → workspace loads with setup wizard |
| 3.5 | Manager logs in with `MGR001` / `manager123` → manager workspace with correct tabs |
| 3.6 | Admin completes hotel setup → `hotel_config`, `hotel_carts`, `hotel_floors` in localStorage |
| 3.7 | Theme toggle → dark/light CSS variables switch; body background changes |
| 3.8 | `/` (unauthenticated) → 3D canvas renders rotating GLB cart with atmospheric effects |
| 3.9 | Manager submits request → new `REQ-xxx` in localStorage; cart shows `OCCUPIED` |
| 3.10 | Admin advances request → `actionState` cycles Sent → In Progress → Completed |
| 3.11 | Navigate to `/carts` → Smart Cart page renders with `ProductScene` |
| 3.12 | Navigate to `/about` → About page renders with philosophy sections |
| 3.13 | Open marketing homepage → Lenis scroll active; smooth page scroll works |
| 3.14 | Open AuthModal → `body.style.overflow === "hidden"`; `window.lenis.stop()` called |
| 3.15 | Admin creates / edits / deletes manager → changes visible immediately and in localStorage |
| 3.16 | `next build` exits 0 with zero TypeScript errors and zero warnings |

---

### Unit Tests

- Verify `isDemoUser()` returns `false` when no `pack_check_user` key is in localStorage.
- Verify `isDemoUser()` returns `true` when user id is `"admin@packcheck.com"`.
- Verify `isDemoUser()` returns `false` for a real user email like `"john@hotel.com"`.
- Verify `DEFAULT_CONFIG` is a plain object reference (not a function call) in `mockDb.ts`.
- Verify the Lenis `useEffect` in `page.tsx` returns early without creating any Lenis
  instance when `isAuthenticated` is `true`.
- Verify `AuthModal` content has `overflow-y-auto` and `max-h-[90vh]` className attributes.

---

### Property-Based Tests

- Generate random `count` values for `GoldParticles` (1–500) and verify `buffersRef.current`
  is initialised exactly once per mount, regardless of how many re-renders occur.
- Generate random `requests` arrays with identical IDs/statuses/actionStates and verify
  `requestsKey` remains stable, preventing `rows` recomputation.
- Generate random viewport widths (320–1920 px) and verify the hero structure has the correct
  element visibility at each major breakpoint (`md`, `lg`).
- Generate random user objects (with various email addresses) and verify `isDemoUser()` only
  returns `true` for the two known demo IDs.

---

### Integration Tests

- Full registration flow: new visitor → register → workspace appears empty (no demo data).
- Full admin flow: register → setup hotel → create manager → manager logs in → manager submits
  request → admin advances request → request completes.
- Theme toggle during 3D scene: switch dark → light → dark three times; verify no console
  WebGL errors and scene remains visually correct.
- Mobile authentication flow: 375×667 viewport → open AuthModal → switch to Register tab →
  scroll down → "Create Account" button visible and clickable → registration succeeds.
- Build integration: `next build` produces zero errors, zero `@ts-ignore` warnings, and the
  output includes the Geist font subset files.

