# Implementation Plan

> **Companion docs:** [bugfix.md](./bugfix.md) · [design.md](./design.md)

## Overview

This task list resolves all 30 defects identified in the Pack-Check codebase audit, following
the exploratory bugfix workflow: exploration tests first, preservation tests second, then
fixes applied in dependency order (dead files → CSS → TypeScript/React → performance →
responsiveness), and finally a full build-and-regression checkpoint.

## Task Dependency Graph

```json
{
  "waves": [
    {
      "wave": 1,
      "tasks": ["1", "2"],
      "description": "Exploration and preservation baseline tests — run before any code changes"
    },
    {
      "wave": 2,
      "tasks": ["3.1", "3.2", "3.3", "3.4", "3.5", "3.6", "3.7", "3.8", "3.9", "3.10"],
      "description": "Dead code and unused file removal (D1–D10) — file deletes are independent of each other"
    },
    {
      "wave": 3,
      "tasks": ["4.1", "4.2"],
      "description": "CSS / style fixes (D11–D12) — depend on 3.2 completing the globals.css merge"
    },
    {
      "wave": 4,
      "tasks": ["5.1", "5.2", "5.3", "5.4", "5.5", "5.6", "5.7", "5.8", "5.9"],
      "description": "TypeScript / React fixes (D14–D22) — safe after dead code removed; tasks are independent of each other"
    },
    {
      "wave": 5,
      "tasks": ["6.1", "6.2", "6.3", "6.4"],
      "description": "Performance optimisations (D23–D26) — depend on TypeScript fixes completing cleanly"
    },
    {
      "wave": 6,
      "tasks": ["7.1", "7.2", "7.3", "7.4"],
      "description": "Responsiveness fixes (D27–D30) — independent of performance fixes; can overlap wave 5"
    },
    {
      "wave": 7,
      "tasks": ["8.1", "8.2"],
      "description": "Fix verification — re-run exploration and preservation checks against the fixed codebase"
    },
    {
      "wave": 8,
      "tasks": ["9"],
      "description": "Final build, lint, and full regression checkpoint"
    }
  ]
}
```

## Tasks


- [-] 1. Write bug condition exploration test
  - **Property 1: Bug Condition** - All 30 Audit Defects Present in Unfixed Codebase
  - **CRITICAL**: This test MUST FAIL on unfixed code — failure confirms the defects exist
  - **DO NOT attempt to fix the test or the code when it fails**
  - **GOAL**: Surface counterexamples that demonstrate each defect category is real
  - **Scoped PBT Approach**: Enumerate concrete, verifiable counterexamples per category:
    - File system: `git ls-files | grep backup` returns `src/components/HotelOpsWorkspace.tsx.backup`
    - DOM: `document.querySelectorAll('#led').length` returns `2` (duplicate LED section)
    - TypeScript: `npx tsc --noEmit` reports errors in `PackCheckModel.tsx` and `ProductScene.tsx`
    - Data: new visitor registration shows pre-seeded demo carts and managers in workspace
    - Layout: viewport 375×667 cuts off AuthModal "Create Account" button with no scroll
    - Layout: viewport 768–1023 px shows blank right half in hero (no fallback image)
  - Run checks on UNFIXED code — expect counterexamples to be present
  - **EXPECTED OUTCOME**: Checks FAIL / return bug-confirming values (this is correct — it proves the defects exist)
  - Document all counterexamples found to guide root-cause understanding
  - Mark task complete when checks are written, run, and failures are documented
  - _Requirements: 1.1–1.30_

- [ ] 2. Write preservation property tests (BEFORE implementing fix)
  - **Property 2: Preservation** - Core Application Behaviours Unchanged by Fixes
  - **IMPORTANT**: Follow observation-first methodology — run against UNFIXED code first
  - Observe: authenticated `/` renders `HotelOpsWorkspace` (not marketing page)
  - Observe: unauthenticated `/` renders full 5-section marketing homepage
  - Observe: Navbar "Login" opens `AuthModal` with Admin / Manager role cards
  - Observe: admin credentials authenticate and route to workspace with setup wizard
  - Observe: `MGR001` / `manager123` loads manager-scoped workspace tabs
  - Observe: hotel setup wizard persists `hotel_config`, `hotel_floors`, `hotel_carts` to localStorage
  - Observe: theme toggle switches dark/light CSS variables; body background changes
  - Observe: 3D cart scene renders rotating GLB with atmospheric shaders on both themes
  - Observe: manager request submission creates `REQ-xxx`; cart moves to `OCCUPIED`
  - Observe: admin request advancement cycles `Sent → In Progress → Completed`
  - Observe: `/carts` renders Smart Cart page with interactive `ProductScene`
  - Observe: `/about` renders About page with philosophy pillars
  - Observe: `window.lenis` is active and smooth scroll works on marketing homepage
  - Observe: AuthModal open sets `body.style.overflow = "hidden"` and calls `window.lenis.stop()`
  - Observe: manager CRUD (create/edit/disable/delete/reset) persists to localStorage
  - Observe: `next build` exits 0 with zero TypeScript errors
  - Write property-based tests that assert all observed behaviours across the input domain
  - Verify all tests PASS on UNFIXED code before implementing any fix
  - **EXPECTED OUTCOME**: Tests PASS (confirms the baseline to preserve)
  - Mark task complete when tests are written, run, and passing on unfixed code
  - _Requirements: 3.1–3.16_


- [ ] 3. Category A — Dead code / unused file removal (D1–D10)

  - [ ] 3.1 Remove `HotelOpsWorkspace.tsx.backup` (D1)
    - Delete `src/components/HotelOpsWorkspace.tsx.backup`
    - Verify `git ls-files | grep backup` returns empty
    - _Bug_Condition: isBugCondition("src/components/HotelOpsWorkspace.tsx.backup") = true (D1)_
    - _Expected_Behavior: file does NOT exist in F′_
    - _Preservation: no component imports this file; deletion has zero runtime impact_
    - _Requirements: 2.1_

  - [ ] 3.2 Remove `src/styles/globals.css`; merge unique tokens into canonical stylesheet (D2, D13)
    - Identify tokens in `src/styles/globals.css` absent from `src/app/globals.css`:
      `--lux-amber`, `--lux-amber-bg`, `--lux-amber-border`, `--lux-blue`, `--lux-blue-bg`, `--lux-blue-border` (dark + light variants)
    - Add missing status tokens inside the existing `:root, .dark {}` and `.light {}` blocks in `src/app/globals.css`
    - Add `.lux-toast-success`, `.lux-toast-error`, `.lux-toast-info` to `@layer components` in `src/app/globals.css`
    - Do NOT copy the `tw-animate-css` import (undeclared dependency — omit it)
    - Delete `src/styles/globals.css`
    - Verify `grep -r "tw-animate-css" src/` returns empty; verify exactly one `globals.css` remains
    - _Bug_Condition: isBugCondition("src/styles/globals.css unimported secondary CSS") = true (D2, D13)_
    - _Expected_Behavior: exactly one globals.css; all lux-tokens co-located_
    - _Preservation: canonical src/app/globals.css is unchanged except for token additions; no visual change_
    - _Requirements: 2.2, 2.11_


  - [ ] 3.3 Remove `src/animation/` empty directory (D3)
    - Delete the empty `src/animation/` directory
    - Verify `find src/animation -type f` returns empty (or directory does not exist)
    - _Bug_Condition: isBugCondition("src/animation/ empty directory") = true (D3)_
    - _Expected_Behavior: directory does NOT exist in F′_
    - _Preservation: no files, no imports — zero runtime impact_
    - _Requirements: 2.3_

  - [ ] 3.4 Remove `hotel-ops/` nested unrelated Next.js project (D4)
    - Delete the entire `hotel-ops/` directory recursively (includes its own `node_modules`, `package.json`, `app/`)
    - Verify `ls hotel-ops/` returns "No such file or directory"
    - _Bug_Condition: isBugCondition("hotel-ops/ nested unrelated Next.js project") = true (D4)_
    - _Expected_Behavior: directory does NOT exist in F′_
    - _Preservation: main application never references hotel-ops/ — zero runtime impact_
    - _Requirements: 2.4_

  - [ ] 3.5 Add redirect page for `src/app/dashboard/` broken nav target (D5)
    - Create `src/app/dashboard/page.tsx` with a minimal client-side redirect to `/`:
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
    - Verify `GET /dashboard` returns 200 and immediately redirects to `/`
    - _Bug_Condition: isBugCondition("src/app/dashboard/ empty, broken nav link") = true (D5)_
    - _Expected_Behavior: /dashboard redirects to / without 404_
    - _Preservation: Requirements 3.1 and 3.2 — authenticated users land on workspace, unauthenticated on marketing page_
    - _Requirements: 2.5_


  - [ ] 3.6 Remove unreferenced scaffold SVGs from `public/` (D6)
    - Grep to confirm none of the five files is referenced in any component or CSS: `public/file.svg`, `public/globe.svg`, `public/next.svg`, `public/vercel.svg`, `public/window.svg`
    - Delete all five files
    - Verify `ls public/*.svg` returns empty (or only user-added SVGs remain)
    - _Bug_Condition: isBugCondition("unreferenced public scaffold SVG assets") = true (D6)_
    - _Expected_Behavior: files do NOT exist in F′_
    - _Preservation: no component references them — zero runtime impact_
    - _Requirements: 2.6_

  - [ ] 3.7 Remove unreferenced design reference images from `public/images/` (D7)
    - Confirm `public/images/hero_clean_bg.png` is actively used — do NOT delete it
    - Grep to confirm the three reference images are unreferenced: `reference.png`, `reference_dark_theme_image.png`, `reference_light_theme_image.png`
    - Delete the three reference image files
    - Verify `ls public/images/reference*.png` returns empty
    - _Bug_Condition: isBugCondition("unreferenced design reference images in public/") = true (D7)_
    - _Expected_Behavior: reference images do NOT exist in F′; hero_clean_bg.png intact_
    - _Preservation: hero_clean_bg.png used in D27 fix is preserved_
    - _Requirements: 2.7_

  - [ ] 3.8 Remove root-level development artefact files (D8)
    - Delete `gen_dark_lobby.json`, `matrix-media-1781676990998-719d6b66.png`, `next-dev.log`, `next-dev.err.log`
    - Add `*.log` and `next-dev.err.log` patterns to `.gitignore` to prevent recurrence
    - Verify each file is absent from the repository root
    - _Bug_Condition: isBugCondition("root-level artefact files") = true (D8)_
    - _Expected_Behavior: artefact files do NOT exist in F′; .gitignore prevents re-creation_
    - _Preservation: no application code references these files — zero runtime impact_
    - _Requirements: 2.8_


  - [ ] 3.9 Apply Geist font variable classNames to `<body>` in `src/app/layout.tsx` (D9)
    - In `src/app/layout.tsx`, rename the font assignments to remove the underscore prefix:
      `const geist = Geist(...)` and `const geistMono = Geist_Mono(...)`
    - Apply `.variable` classNames to `<body>`:
      `<body className={\`${geist.variable} ${geistMono.variable} font-sans antialiased\`}>`
    - Verify `<body>` className includes the Geist CSS variable class in DevTools
    - Verify Geist woff2 subset appears in DevTools > Network > Fonts
    - _Bug_Condition: isBugCondition("_geist / _geistMono unused font variables") = true (D9)_
    - _Expected_Behavior: body carries Geist variable class; Next.js font optimisation injects subset_
    - _Preservation: visual change from system font to Geist is intentional, not a regression; layout/spacing unchanged_
    - _Requirements: 2.9_

  - [ ] 3.10 Consolidate `use-mobile` hook to single source of truth (D10)
    - Canonical hook: `src/hooks/use-mobile.ts`
    - Replace the implementation in `src/components/ui/use-mobile.tsx` with a re-export only:
      `export { useIsMobile } from "@/hooks/use-mobile";`
    - Verify all existing import paths (`@/components/ui/use-mobile`) continue to compile without changes
    - Verify no duplicate `useIsMobile` implementation exists in the codebase
    - _Bug_Condition: isBugCondition("src/components/ui/use-mobile.tsx duplicate hook") = true (D10)_
    - _Expected_Behavior: single implementation in hooks/use-mobile.ts; ui/use-mobile.tsx is re-export only_
    - _Preservation: all existing import sites work without modification_
    - _Requirements: 2.10_


- [ ] 4. Category B — CSS / style fixes (D11–D13)

  - [ ] 4.1 Ensure `html.light { color-scheme: light; }` is present in `@layer base` (D11)
    - Open `src/app/globals.css` and locate the `@layer base` block
    - Confirm both rules are present inside `@layer base`:
      ```css
      html { color-scheme: dark; }
      html.light { color-scheme: light; }
      ```
    - If either rule is missing or outside `@layer base`, add / move it
    - Verify in DevTools: inspect `<html class="light">` > Styles > `color-scheme: light` is shown
    - _Bug_Condition: isBugCondition(".light {} missing color-scheme: light on html") = true (D11)_
    - _Expected_Behavior: html.light carries color-scheme: light; OS scrollbars and form controls render in light mode_
    - _Preservation: dark theme color-scheme: dark unchanged; next-themes class injection unaffected_
    - _Requirements: 2.12_

  - [ ] 4.2 Fix `LEDOperationalSection` design-language deviation (D12)
    - File: `src/components/LEDOperationalSection.tsx`
    - On the feature list item wrapper `<motion.div>` (Battery/Wifi/Bell rows):
      - Change `rounded-xl` → `rounded-none`
      - Change `hover:bg-[var(--lux-surface)]` → `hover:border-[var(--lux-border-hover)]`
      - Add `border border-transparent` as the default state
    - On the icon container `<div>` inside each list item: change `rounded-lg` → `rounded-none`
    - Leave unchanged: LED device frame (`rounded-3xl`, `rounded-2xl`), badge (`rounded-full`), and all internal device-chrome elements
    - Verify feature list items show gold border on hover, not background fill
    - _Bug_Condition: isBugCondition("LEDOperationalSection rounded-xl/hover classes") = true (D12)_
    - _Expected_Behavior: feature list items use rounded-none and gold-border hover, matching zero-radius design language_
    - _Preservation: LED device mockup internal styling unchanged; section renders visually identical except hover treatment_
    - _Requirements: 2.13_


- [ ] 5. Category C — TypeScript / React fixes (D14–D22)

  - [ ] 5.1 Type `PackCheckModel` props with proper interface instead of `any` (D14)
    - File: `src/components/PackCheckModel.tsx`
    - Add import: `import type { ThreeElements } from "@react-three/fiber";`
    - Define typed interface:
      ```tsx
      type PackCheckModelProps = {
        isReflected?: boolean;
      } & Omit<ThreeElements["primitive"], "object">;
      ```
    - Replace `...props: any` destructure with `{ isReflected = false, ...props }: PackCheckModelProps`
    - Run `npx tsc --noEmit` — confirm zero errors on this file
    - _Bug_Condition: isBugCondition("PackCheckModel ...props: any") = true (D14)_
    - _Expected_Behavior: npx tsc --noEmit exits 0; no any-cast in PackCheckModel.tsx_
    - _Preservation: component API and visual output unchanged; only type annotation added_
    - _Requirements: 2.14_

  - [ ] 5.2 Add TypeScript module augmentation for custom shader material JSX (D15)
    - Create `src/types/three-extend.d.ts`:
      ```ts
      declare module "@react-three/fiber" {
        interface ThreeElements {
          premiumFloorMaterial: ThreeElements["shaderMaterial"];
        }
      }
      ```
    - Remove all `{/* @ts-ignore */}` comments that guard `<premiumFloorMaterial>` usages in `src/components/ProductScene.tsx`
    - Run `npx tsc --noEmit` — confirm zero errors on ProductScene.tsx
    - _Bug_Condition: isBugCondition("ProductScene @ts-ignore on shader JSX") = true (D15)_
    - _Expected_Behavior: @ts-ignore removed; tsc passes; premiumFloorMaterial is a typed JSX element_
    - _Preservation: 3D scene renders identically; shader behaviour unchanged_
    - _Requirements: 2.15_


  - [ ] 5.3 Render `<Analytics>` unconditionally to eliminate hydration mismatch (D16)
    - File: `src/app/layout.tsx`
    - Remove the `{process.env.NODE_ENV === "production" && <Analytics />}` conditional
    - Replace with unconditional `<Analytics />`
    - Note: `@vercel/analytics/next` is a no-op outside Vercel production environments
    - Run `next build && next start` in production mode; confirm no React hydration warning #418/#423 in browser console
    - _Bug_Condition: isBugCondition("Analytics conditional render causing hydration") = true (D16)_
    - _Expected_Behavior: Analytics renders unconditionally; no hydration mismatch warning_
    - _Preservation: analytics behaviour in production unchanged; no-op in development_
    - _Requirements: 2.16_

  - [ ] 5.4 Type `window.lenis` via global augmentation (D17)
    - Create `src/types/globals.d.ts`:
      ```ts
      import type Lenis from "lenis";
      declare global {
        interface Window {
          lenis?: Lenis;
        }
      }
      export {};
      ```
    - In `src/app/page.tsx`: replace `(window as any).lenis = lenis` → `window.lenis = lenis` and `(window as any).lenis = null` → `window.lenis = undefined`
    - In `src/components/AuthModal.tsx`: replace `const globalLenis = (window as any).lenis` → `const globalLenis = window.lenis`
    - Run `npx tsc --noEmit` — confirm zero `any` cast errors on these files
    - _Bug_Condition: isBugCondition("(window as any).lenis untyped cast") = true (D17)_
    - _Expected_Behavior: window.lenis is typed; no as-any casts; tsc passes_
    - _Preservation: Lenis stop/resume in AuthModal (Requirement 3.14) continues to work_
    - _Requirements: 2.17_


  - [ ] 5.5 Remove duplicate `LEDOperationalSection` render in `src/app/page.tsx` (D18)
    - File: `src/app/page.tsx`
    - Locate the second `<LEDOperationalSection />` render — the one that appears after the Vision Intelligence section close tag (after the first `{/* ══════ LED GUIDANCE ══════ */}` that is correctly placed between RFID and Vision)
    - Remove the second `{/* ══════ LED GUIDANCE ══════ */}` comment block and its associated `<LEDOperationalSection />` call
    - Verify `document.querySelectorAll('#led').length === 1` in browser DevTools
    - _Bug_Condition: isBugCondition("LEDOperationalSection rendered twice in page.tsx") = true (D18)_
    - _Expected_Behavior: exactly one <section id="led"> in the DOM_
    - _Preservation: the correctly-placed LED section between RFID and Vision remains; page section order unchanged_
    - _Requirements: 2.18_

  - [ ] 5.6 Fix `isDemoUser()` fallthrough for unauthenticated visitors in `mockDb.ts` (D19)
    - File: `src/lib/mockDb.ts`
    - Replace the current `if (!userStr) return true` guard with `if (!userStr) return false`
    - Update the SSR guard from `if (typeof window === "undefined") return true` to `return false`
    - Add proper demo-account check:
      ```ts
      try {
        const user = JSON.parse(userStr);
        return user.id === "admin@packcheck.com" || user.id === "MGR001";
      } catch {
        return false;
      }
      ```
    - Write and run unit tests:
      - `isDemoUser()` returns `false` when no `pack_check_user` in localStorage
      - `isDemoUser()` returns `true` when user id is `"admin@packcheck.com"`
      - `isDemoUser()` returns `false` for a real user email like `"john@hotel.com"`
    - Verify: new visitor registration starts workspace with zero carts, zero managers
    - _Bug_Condition: isBugCondition("isDemoUser() returns true for unauthenticated") = true (D19)_
    - _Expected_Behavior: new registrations start with empty state; demo accounts still receive seed data_
    - _Preservation: Requirements 3.6 (hotel setup persists) and 3.15 (manager CRUD persists) unaffected; save* functions unchanged_
    - _Requirements: 2.19_


  - [ ] 5.7 Hoist `DEFAULT_CONFIG_FALLBACK` to module-level constant (D20)
    - File: `src/context/AuthContext.tsx` (and `src/lib/mockDb.ts` if exporting from there)
    - Check if `DEFAULT_CONFIG` is already exported from `mockDb.ts`; if so, import it directly
    - If importing creates a circular dependency, define a minimal inline module-level constant in `AuthContext.tsx`:
      ```ts
      const DEFAULT_CONFIG: HotelConfig = {
        hotelName: "", city: "", state: "", country: "", areaCode: "",
        floorsCount: 0, cartsCount: 0, setupCompleted: false, isConfigured: false,
      };
      ```
    - Remove the function declaration inside `AuthProvider` body
    - Update all usages from `DEFAULT_CONFIG_FALLBACK()` → `DEFAULT_CONFIG`
    - Verify `DEFAULT_CONFIG` is a plain object reference (not a function call) — confirm with unit test
    - _Bug_Condition: isBugCondition("DEFAULT_CONFIG_FALLBACK() recreated per render") = true (D20)_
    - _Expected_Behavior: DEFAULT_CONFIG is a stable module-level constant; not recreated on renders_
    - _Preservation: hotel config state initialisation value identical; wizard flow (Requirement 3.6) unchanged_
    - _Requirements: 2.20_

  - [ ] 5.8 Replace "Continue with Google" with honest "Demo Login" button (D21)
    - File: `src/components/RegisterForm.tsx`
    - Rename handler `handleGoogleSignUp` → `handleDemoLogin`
    - Change button label from "Continue with Google" → "Demo Login"
    - Remove the Google SVG icon from the button
    - Update `statusText` message from "Verifying Google Account..." → "Loading demo profile..."
    - Preserve the underlying `login("alexander.laurent@luxuryhotel.com", ...)` call — only the label changes
    - Verify button is labelled "Demo Login" with no Google branding in the rendered UI
    - _Bug_Condition: isBugCondition("'Continue with Google' misleading mock OAuth") = true (D21)_
    - _Expected_Behavior: button reads "Demo Login"; no Google icon; status text is honest_
    - _Preservation: demo login credentials and auth flow (Requirement 3.3, 3.4) unchanged_
    - _Requirements: 2.21_


  - [ ] 5.9 Replace `h-px` battery bar with accessible `role="progressbar"` pattern (D22)
    - File: `src/components/HotelOpsWorkspace.tsx`
    - Locate the fleet table battery bar (`h-px` element with inline `backgroundColor` width percentage)
    - Replace with accessible flex-based progress bar:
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
    - Verify `role="progressbar"` and `aria-valuenow` attributes are present in the DOM
    - Verify bar renders visibly at `h-1.5` (6 px) height
    - _Bug_Condition: isBugCondition("Fleet battery bar h-px non-semantic pattern") = true (D22)_
    - _Expected_Behavior: progressbar has ARIA role; h-1.5 height; amber colour below 20%_
    - _Preservation: fleet table data display and cart management (Requirement 3.10) unchanged_
    - _Requirements: 2.22_


- [ ] 6. Category D — Performance optimisations (D23–D26)

  - [ ] 6.1 Guard Lenis RAF loop strictly behind `isAuthenticated` check (D23)
    - File: `src/app/page.tsx`
    - Ensure `if (isAuthenticated) return;` is the very first statement in the Lenis `useEffect`
    - Use a named arrow function for `raf` to ensure the reference captured in `rafId` is stable:
      ```ts
      const raf = (time: number) => { lenis.raf(time); rafId = requestAnimationFrame(raf); };
      rafId = requestAnimationFrame(raf);
      ```
    - Ensure cleanup returns `window.lenis = undefined` before `lenis.destroy()` and `cancelAnimationFrame(rafId)`
    - Write unit test: with `isAuthenticated = true`, verify no Lenis instance is created and no RAF is scheduled
    - _Bug_Condition: isBugCondition("Lenis RAF loop starts before auth guard check") = true (D23)_
    - _Expected_Behavior: authenticated page load creates no Lenis instance; no RAF leak_
    - _Preservation: Lenis smooth scroll active for unauthenticated visitors (Requirement 3.13); AuthModal stops Lenis (Requirement 3.14)_
    - _Requirements: 2.23_

  - [ ] 6.2 Stabilise particle position buffers using `useRef` in `ProductScene.tsx` (D24)
    - File: `src/components/ProductScene.tsx`
    - For `GoldParticles`: replace `useMemo` buffer allocations with `useRef<{...} | null>(null)`
    - Initialise buffers synchronously on first render only: `if (!buffersRef.current) { ... buffersRef.current = { positions, speeds, phases, radii }; }`
    - Apply the identical `useRef` pattern to `DayParticles`
    - Verify: theme toggle does not trigger GC spike; particle buffers are stable across mount/unmount
    - Write property-based test: generate random `count` values (1–500); verify `buffersRef.current` is initialised exactly once per mount regardless of re-renders
    - _Bug_Condition: isBugCondition("particle Float32Array reallocated on every mount") = true (D24)_
    - _Expected_Behavior: buffers allocated once per mount; no GC pressure on theme switches_
    - _Preservation: particle visual output unchanged (same initialisation logic, only allocation timing differs); 3D scene (Requirement 3.8) unaffected_
    - _Requirements: 2.24_


  - [ ] 6.3 Avoid WebGL object recreation on theme switch via `<group visible>` (D25)
    - File: `src/components/ProductScene.tsx`
    - In `SceneContent`, replace the conditional render pattern `{isDark && <Component />}` with always-mounted groups controlled by `visible`:
      ```tsx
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
    - Three.js `visible=false` suppresses GPU draw calls without destroying WebGL objects
    - Verify: switching theme dark → light → dark three times produces no console WebGL errors
    - Verify: scene renders visually correct on both themes after the change
    - _Bug_Condition: isBugCondition("WebGL objects recreated on theme switch") = true (D25)_
    - _Expected_Behavior: <group visible> changes; WebGL inspector shows same material count across theme switches_
    - _Preservation: 3D cart scene (Requirement 3.8) and theme toggle (Requirement 3.7) work identically to F_
    - _Requirements: 2.25_

  - [ ] 6.4 Stabilise `requests` reference in `RequestActivityPage` `useMemo` (D26)
    - File: `src/components/HotelOpsWorkspace.tsx` — `RequestActivityPage` inner component
    - Add a serialised key memo above the `rows` memo:
      ```tsx
      const requestsKey = useMemo(
        () => requests.map(r => `${r.id}:${r.status}:${r.actionState}`).join(","),
        [requests]
      );
      ```
    - Update `rows` `useMemo` to depend on `requestsKey` instead of `requests`:
      ```tsx
      const rows = useMemo(() => { /* existing logic */ }, [requestsKey, filter, search, sortDirection, sortKey]);
      ```
    - Write property-based test: generate random `requests` arrays with identical IDs/statuses/actionStates; verify `requestsKey` remains stable, preventing `rows` recomputation
    - Verify via console trace: cart status update does NOT trigger `rows` recomputation
    - _Bug_Condition: isBugCondition("requests useMemo unstable array reference") = true (D26)_
    - _Expected_Behavior: rows memo recomputes only when request IDs/statuses/actionStates change_
    - _Preservation: request filtering and sorting (Requirement 3.9, 3.10) produce identical results; only re-render frequency reduced_
    - _Requirements: 2.26_


- [ ] 7. Category E — Responsiveness fixes (D27–D30)

  - [ ] 7.1 Add hero fallback image below `lg` breakpoint (D27)
    - File: `src/app/page.tsx`
    - Confirm `import Image from "next/image"` is present at the top of the file; add if missing
    - Replace the current single `hidden lg:block` right-column `<div>` with a dual-layer structure:
      ```tsx
      {/* md to lg: static product image fallback */}
      <div className="hidden md:block lg:hidden relative h-full pointer-events-none overflow-hidden">
        <Image
          src="/images/hero_clean_bg.png"
          alt="Pack-Check smart service cart"
          fill
          className="object-cover object-center"
          priority
        />
      </div>
      {/* lg+: live 3D scene */}
      <div className="hidden lg:block relative h-full pointer-events-none">
        <div className="absolute inset-0 -top-[5%]">
          <ProductScene />
        </div>
      </div>
      ```
    - Note: below `md` (< 768 px) the grid is single-column with hero text — no product image needed
    - Verify at viewport 768–1023 px: hero right column shows `hero_clean_bg.png`
    - Verify at viewport ≥ 1024 px: `ProductScene` renders as before
    - _Bug_Condition: isBugCondition("hero 3D column hidden with no fallback < lg") = true (D27)_
    - _Expected_Behavior: viewport 768–1023 px shows hero_clean_bg.png in right column_
    - _Preservation: lg+ 3D scene (Requirement 3.8, 3.11) unchanged; marketing homepage layout (Requirement 3.2) intact_
    - _Requirements: 2.27_

  - [ ] 7.2 Hide telemetry overlay on narrow mobile in `CartsPage` (D28)
    - File: `src/app/carts/page.tsx`
    - Locate the telemetry overlay widget (`absolute top-6 left-6 max-w-[200px]`)
    - Add `hidden sm:block` (or `hidden sm:flex` if the element uses flex) to hide it on screens narrower than 640 px:
      ```tsx
      <div className="hidden sm:block absolute top-6 left-6 max-w-[200px] ...">
      ```
    - Verify at viewport 375 px: overlay is absent and 3D canvas is unclipped
    - Verify at viewport ≥ 640 px: overlay renders as before
    - _Bug_Condition: isBugCondition("CartsPage telemetry overlay clips canvas on mobile") = true (D28)_
    - _Expected_Behavior: overlay hidden on < sm; canvas unclipped; sm+ behaviour identical_
    - _Preservation: `/carts` Smart Cart page (Requirement 3.11) and 3D scene unchanged at sm+ viewports_
    - _Requirements: 2.28_


  - [ ] 7.3 Add collapsible hamburger drawer sidebar for `HotelOpsWorkspace` on mobile (D29)
    - File: `src/components/HotelOpsWorkspace.tsx`
    - Add `const [sidebarOpen, setSidebarOpen] = useState(false);` to `HotelOpsWorkspace`
    - Add hamburger button to the workspace top bar (visible only on `< md`):
      ```tsx
      <button
        className="md:hidden ..."
        onClick={() => setSidebarOpen(true)}
        aria-label="Open navigation"
      >
        <Menu className="w-4 h-4" />
      </button>
      ```
    - Update `<aside>` visibility: permanent inline on `md+`; fixed overlay drawer on mobile:
      ```tsx
      <aside className={cn(
        "flex flex-col",
        "md:relative md:flex",
        sidebarOpen ? "fixed inset-y-0 left-0 z-50 flex" : "hidden"
      )}>
      ```
    - Add semi-transparent backdrop when drawer is open:
      ```tsx
      {sidebarOpen && (
        <div
          className="fixed inset-0 z-40 md:hidden"
          style={{ backgroundColor: "var(--lux-overlay)" }}
          onClick={() => setSidebarOpen(false)}
        />
      )}
      ```
    - Call `setSidebarOpen(false)` inside nav item `onClick` handlers to close drawer on navigation
    - Verify at viewport < 768 px: hamburger button visible; sidebar drawer opens/closes correctly
    - Verify at viewport ≥ 768 px: sidebar renders identically to current behaviour
    - _Bug_Condition: isBugCondition("HotelOpsWorkspace sidebar compresses on mobile") = true (D29)_
    - _Expected_Behavior: viewport < 768 px shows hamburger; drawer opens; md+ sidebar unchanged_
    - _Preservation: all workspace tabs, admin CRUD (Requirement 3.15), and request actions (Requirements 3.9, 3.10) remain fully functional_
    - _Requirements: 2.29_

  - [ ] 7.4 Add `max-h-[90vh]` + `overflow-y-auto` to `AuthModal` content (D30)
    - File: `src/components/AuthModal.tsx`
    - Add `max-h-[90vh]` to the outer `<motion.div>` modal container
    - Add `max-h-[90vh] overflow-y-auto` to the right-side form panel `<div>` (the interactive panel with `p-8 sm:p-12`):
      ```tsx
      <div className="p-8 sm:p-12 flex flex-col relative justify-between
                      max-h-[90vh] overflow-y-auto"
           style={{ backgroundColor: "var(--lux-bg)" }}>
      ```
    - Write unit test: verify `AuthModal` content wrapper has `overflow-y-auto` and `max-h-[90vh]` classNames
    - Verify at viewport 375×667: AuthModal form is scrollable; "Create Account" button is visible and clickable
    - Verify on tall viewports: `min-h-[500px]` constraint still enforced; modal appearance unchanged
    - _Bug_Condition: isBugCondition("AuthModal no max-h scroll on short viewports") = true (D30)_
    - _Expected_Behavior: modal stays within 90vh; form panel scrolls internally on short screens_
    - _Preservation: AuthModal open/close (Requirement 3.3), role selection, login and registration flows (Requirements 3.4, 3.5) unchanged_
    - _Requirements: 2.30_


- [ ] 8. Fix verification — re-run bug condition exploration test to confirm all 30 defects resolved

  - [ ] 8.1 Verify bug condition exploration test now passes
    - **Property 1: Expected Behavior** - All 30 Audit Defects Resolved
    - **IMPORTANT**: Re-run the SAME checks from task 1 — do NOT write new checks
    - The checks from task 1 encode the expected behavior for each defect
    - When all checks pass, it confirms `expectedBehavior(artifact)` is satisfied for every defect
    - Run file-system checks: confirm all dead files deleted (D1–D8, D10)
    - Run TypeScript check: `npx tsc --noEmit` exits 0 with zero errors (D14, D15, D17)
    - Run DOM check: `document.querySelectorAll('#led').length === 1` (D18)
    - Run data check: new visitor registration starts empty workspace (D19)
    - Run layout checks: 768–1023 px hero shows image; 375×667 AuthModal scrollable (D27, D30)
    - **EXPECTED OUTCOME**: All checks PASS (confirms all 30 defects are fixed)
    - _Requirements: 2.1–2.30_

  - [ ] 8.2 Verify preservation tests still pass
    - **Property 2: Preservation** - No Regression on Non-Buggy Application Paths
    - **IMPORTANT**: Re-run the SAME tests from task 2 — do NOT write new tests
    - Run all preservation tests against F′ (the fixed codebase)
    - Confirm all 16 preservation clauses (Requirements 3.1–3.16) pass without change
    - **EXPECTED OUTCOME**: All preservation tests PASS (confirms no regressions)
    - _Requirements: 3.1–3.16_

- [ ] 9. Checkpoint — Full build, lint, and regression verification

  - Ensure `next build` exits 0 with zero TypeScript errors (Requirement 3.16)
  - Ensure zero `@ts-ignore` comments remain in `PackCheckModel.tsx` and `ProductScene.tsx`
  - Ensure no React hydration warnings appear in a production build (`next start`)
  - Verify marketing homepage renders all five sections for unauthenticated visitors
  - Verify authenticated workspace renders `HotelOpsWorkspace` correctly
  - Verify theme toggle switches dark/light across both homepage and workspace
  - Verify 3D scene renders on `/carts` and on the marketing homepage
  - Verify `/about` page renders correctly
  - Confirm `next-dev.log` and `next-dev.err.log` are listed in `.gitignore`
  - If any test or build check fails, investigate and resolve before marking complete
  - Ask the user if any questions arise.


## Notes

- **Scope**: All changes are purely subtractive or corrective. No new features, no API surface changes, no visual redesigns.
- **hotel-ops/ deletion (3.4)**: The nested project has its own `node_modules` — deleting it will free significant disk space. Confirm with the user before executing if there is any chance the directory is actively used.
- **hero_clean_bg.png (3.7, 7.1)**: This file is actively used. Do NOT delete it. It is the fallback image for the D27 hero fix.
- **D13 resolved by D2**: Deleting `src/styles/globals.css` and merging its tokens into `src/app/globals.css` satisfies both D2 and D13. No separate task is needed for D13.
- **TypeScript strictness**: After D14, D15, D17 are applied, run `npx tsc --noEmit` to confirm the overall type-error count reaches zero. If new errors surface from the Next.js version in use, resolve them before marking 5.x tasks complete.
- **Next.js version**: Before writing any code, check `node_modules/next/dist/docs/` for breaking-change notes relevant to the APIs touched (font loader, Analytics, useRouter, Image).
- **Property-based tests**: Tasks 1, 2, 6.2, 6.4 include property-based test requirements. Use whatever test framework is already configured in the project (`package.json` scripts). If none is present, set one up before writing PBT assertions.
- **Build check**: `next build` must exit 0 after every category is completed, not just at the final checkpoint. Run it after tasks 3, 4, 5, 6, and 7 to catch regressions early.
