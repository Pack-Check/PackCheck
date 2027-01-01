/**
 * Bug Condition Exploration Test — Task 1
 *
 * Validates: Requirements 1.1–1.30 (all 30 audit defects)
 *
 * CRITICAL: This test MUST FAIL on unfixed code — failure confirms the defects exist.
 * DO NOT attempt to fix the test or the code when it fails.
 *
 * Each test asserts the CORRECT / FIXED state. Because the codebase is unfixed, every
 * assertion that proves a defect will fail, producing a counterexample that documents
 * the real bug. Tests that happen to pass mean the defect is NOT present (no fix needed).
 */

import { describe, test, expect } from "vitest";
import { readFileSync, existsSync, readdirSync } from "fs";
import { join } from "path";

// Vitest compatibility: fail function
function fail(message: string): never {
  throw new Error(message);
}

const ROOT = join(__dirname, "..", "..");
const SRC = join(ROOT, "src");

// ─────────────────────────────────────────────────────────────────────────────
// Helper
// ─────────────────────────────────────────────────────────────────────────────
function src(...parts: string[]) {
  return join(SRC, ...parts);
}
function root(...parts: string[]) {
  return join(ROOT, ...parts);
}
function read(filePath: string) {
  return readFileSync(filePath, "utf8");
}

// ─────────────────────────────────────────────────────────────────────────────
// D1 — HotelOpsWorkspace.tsx.backup should NOT exist
// ─────────────────────────────────────────────────────────────────────────────
describe("D1 — Dead file: HotelOpsWorkspace.tsx.backup", () => {
  test("backup file does not exist in src/components/", () => {
    const backupPath = src("components", "HotelOpsWorkspace.tsx.backup");
    // CORRECT state: file must NOT exist
    // BUG: file exists → this assertion FAILS → counterexample: file found at path
    expect(existsSync(backupPath)).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D2 — src/styles/globals.css should NOT exist (unimported secondary CSS)
// ─────────────────────────────────────────────────────────────────────────────
describe("D2 — Dead file: src/styles/globals.css", () => {
  test("src/styles/globals.css does not exist", () => {
    const stylesGlobals = src("styles", "globals.css");
    // CORRECT state: file must NOT exist
    // BUG: file exists unimported → FAILS
    expect(existsSync(stylesGlobals)).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D3 — src/animation/ should NOT exist (empty directory)
// ─────────────────────────────────────────────────────────────────────────────
describe("D3 — Dead directory: src/animation/", () => {
  test("src/animation/ directory does not exist or contains files", () => {
    const animDir = src("animation");
    if (!existsSync(animDir)) {
      // Directory already removed — PASSES (no bug)
      return;
    }
    const files = readdirSync(animDir);
    // CORRECT state: directory must not exist or must have content
    // BUG: empty directory exists → FAILS
    expect(files.length).toBeGreaterThan(0);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D4 — hotel-ops/ nested project should NOT exist
// ─────────────────────────────────────────────────────────────────────────────
describe("D4 — Nested project: hotel-ops/", () => {
  test("hotel-ops/ directory does not exist at project root", () => {
    const hotelOpsDir = root("hotel-ops");
    // CORRECT state: directory must NOT exist
    // BUG: nested Next.js project exists → FAILS
    expect(existsSync(hotelOpsDir)).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D5 — src/app/dashboard/ should have a page.tsx
// ─────────────────────────────────────────────────────────────────────────────
describe("D5 — Empty route: src/app/dashboard/", () => {
  test("src/app/dashboard/page.tsx exists", () => {
    const dashboardPage = src("app", "dashboard", "page.tsx");
    // CORRECT state: page.tsx must exist
    // BUG: directory is empty → FAILS
    expect(existsSync(dashboardPage)).toBe(true);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D6 — Unreferenced scaffold SVGs in public/ should NOT exist
// ─────────────────────────────────────────────────────────────────────────────
describe("D6 — Unreferenced scaffold SVGs in public/", () => {
  const scaffoldSVGs = ["file.svg", "globe.svg", "next.svg", "vercel.svg", "window.svg"];

  test.each(scaffoldSVGs)("public/%s does not exist", (fileName) => {
    const filePath = root("public", fileName);
    // CORRECT state: file must NOT exist
    // BUG: scaffold SVG present → FAILS
    expect(existsSync(filePath)).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D7 — Unreferenced design reference images should NOT exist
// ─────────────────────────────────────────────────────────────────────────────
describe("D7 — Unreferenced reference images in public/images/", () => {
  const refImages = [
    "reference.png",
    "reference_dark_theme_image.png",
    "reference_light_theme_image.png",
  ];

  test.each(refImages)("public/images/%s does not exist", (fileName) => {
    const filePath = root("public", "images", fileName);
    // CORRECT state: reference images must NOT exist
    // BUG: design reference image present → FAILS
    expect(existsSync(filePath)).toBe(false);
  });

  test("public/images/hero_clean_bg.png does not exist (unused asset removed)", () => {
    const heroBg = root("public", "images", "hero_clean_bg.png");
    expect(existsSync(heroBg)).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D8 — Root-level development artefact files should NOT exist
// ─────────────────────────────────────────────────────────────────────────────
describe("D8 — Root artefact files", () => {
  const artefacts = [
    "gen_dark_lobby.json",
    "matrix-media-1781676990998-719d6b66.png",
    "next-dev.log",
    "next-dev.err.log",
  ];

  test.each(artefacts)("%s does not exist at project root", (fileName) => {
    const filePath = root(fileName);
    // CORRECT state: artefact must NOT exist
    // BUG: artefact file present at root → FAILS
    expect(existsSync(filePath)).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D9 — Geist font variables must be applied to <body>
// ─────────────────────────────────────────────────────────────────────────────
describe("D9 — layout.tsx: Geist font variables applied to <body>", () => {
  test("body className includes geist.variable and geistMono.variable", () => {
    const layoutSrc = read(src("app", "layout.tsx"));

    // CORRECT state: variables named without underscore prefix, applied to body
    // BUG: variables are _geist / _geistMono and NOT applied to <body> → FAILS
    const hasUnderscoreGeist = /const _geist\s*=/.test(layoutSrc);
    const hasUnderscoreGeistMono = /const _geistMono\s*=/.test(layoutSrc);
    const bodyAppliesVariables = /body[^>]*\{[^}]*\.variable[^}]*\}/.test(layoutSrc) ||
      /body className=.*\.variable/.test(layoutSrc);

    // Both underscore-prefixed AND not applied to body → bug confirmed
    // Assertion of correct state: must NOT have underscore prefix variables unused
    expect(hasUnderscoreGeist && !bodyAppliesVariables).toBe(false);
    expect(hasUnderscoreGeistMono && !bodyAppliesVariables).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D10 — use-mobile hook: only one implementation, not two
// ─────────────────────────────────────────────────────────────────────────────
describe("D10 — Duplicate useIsMobile hook removed", () => {
  test("src/components/ui/use-mobile.tsx does not exist (removed)", () => {
    const uiHookPath = src("components", "ui", "use-mobile.tsx");
    expect(existsSync(uiHookPath)).toBe(false);
  });

  test("src/hooks/use-mobile.ts does not exist (unused hook removed)", () => {
    const canonicalPath = src("hooks", "use-mobile.ts");
    expect(existsSync(canonicalPath)).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D11 — globals.css: html.light { color-scheme: light } inside @layer base
// ─────────────────────────────────────────────────────────────────────────────
describe("D11 — globals.css: html.light color-scheme rule", () => {
  test("html.light { color-scheme: light } exists in @layer base", () => {
    const globalsCss = read(src("app", "globals.css"));

    // CORRECT state: rule must be present inside @layer base
    // Extract @layer base block
    const layerBaseMatch = globalsCss.match(/@layer base\s*\{([\s\S]*?)\n\}/);
    if (!layerBaseMatch) {
      // No @layer base found at all — bug
      fail("@layer base block not found in src/app/globals.css");
      return;
    }
    const layerBaseContent = layerBaseMatch[1];
    const hasLightColorScheme = /html\.light\s*\{[^}]*color-scheme\s*:\s*light/.test(layerBaseContent);
    // BUG: rule is MISSING from @layer base → FAILS (confirms D11 is present)
    expect(hasLightColorScheme).toBe(true);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D12 — LEDOperationalSection removed (legacy home section)
// ─────────────────────────────────────────────────────────────────────────────
describe("D12 — LEDOperationalSection removed", () => {
  test("LEDOperationalSection.tsx does not exist (legacy component removed)", () => {
    const ledPath = src("components", "LEDOperationalSection.tsx");
    expect(existsSync(ledPath)).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D13 — TypeScript: PackCheckModel uses typed props, not `any`
// ─────────────────────────────────────────────────────────────────────────────
describe("D13/D14 — PackCheckModel: props typed correctly", () => {
  test("PackCheckModel.tsx does not use ...props: any", () => {
    const modelSrc = read(src("components", "PackCheckModel.tsx"));
    // CORRECT state: should use proper typed interface
    // BUG: ...props: any present → FAILS
    const hasPropsAny = /\.\.\.[a-zA-Z_]+\s*:\s*any/.test(modelSrc);
    expect(hasPropsAny).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D15 — ProductScene: no @ts-ignore comments
// ─────────────────────────────────────────────────────────────────────────────
describe("D15 — ProductScene.tsx: no @ts-ignore comments", () => {
  test("ProductScene.tsx contains no @ts-ignore comments", () => {
    const productSceneSrc = read(src("components", "ProductScene.tsx"));
    // CORRECT state: @ts-ignore must not be present
    // BUG: @ts-ignore used to suppress shader JSX type errors → FAILS
    const hasTsIgnore = /@ts-ignore/.test(productSceneSrc);
    expect(hasTsIgnore).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D16 — layout.tsx: Analytics rendered unconditionally
// ─────────────────────────────────────────────────────────────────────────────
describe("D16 — layout.tsx: Analytics not conditionally rendered", () => {
  test("Analytics is not wrapped in NODE_ENV check", () => {
    const layoutSrc = read(src("app", "layout.tsx"));
    // CORRECT state: Analytics must render unconditionally
    // BUG: conditional NODE_ENV === 'production' guard → FAILS
    const hasConditionalAnalytics =
      /NODE_ENV.*['"]\s*===\s*['"]production['"].*<Analytics/.test(layoutSrc) ||
      /process\.env\.NODE_ENV.*&&.*<Analytics/.test(layoutSrc);
    expect(hasConditionalAnalytics).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D17 — page.tsx: no (window as any).lenis casts
// ─────────────────────────────────────────────────────────────────────────────
describe("D17 — page.tsx: window.lenis typed, no as-any cast", () => {
  test("page.tsx does not use (window as any).lenis", () => {
    const pageSrc = read(src("app", "page.tsx"));
    // CORRECT state: window.lenis typed via globals.d.ts
    // BUG: (window as any).lenis cast present → FAILS
    const hasWindowAsAny = /\(window as any\)\.lenis/.test(pageSrc);
    expect(hasWindowAsAny).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D18 — page.tsx: PrecisionSensingSection rendered exactly once
// ─────────────────────────────────────────────────────────────────────────────
describe("D18 — page.tsx: PrecisionSensingSection not duplicated", () => {
  test("PrecisionSensingSection appears exactly once in page.tsx JSX", () => {
    const pageSrc = read(src("app", "page.tsx"));
    const matches = pageSrc.match(/<PrecisionSensingSection\s*\/>/g) || [];
    expect(matches.length).toBe(1);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D19 — mockDb.ts: No demo data, no isDemoUser() function
// Production-ready: all get*() return empty arrays for fresh installs
// ─────────────────────────────────────────────────────────────────────────────
describe("D19 — mockDb.ts: production-ready, no demo/seed data", () => {
  test("mockDb.ts does not contain hardcoded demo hotel config", () => {
    const mockDbSrc = read(src("lib", "mockDb.ts"));
    const hasDemoHotel = /Grand Horizon|DEMO_CONFIG|demo account/i.test(mockDbSrc);
    expect(hasDemoHotel).toBe(false);
  });

  test("mockDb.ts does not contain hardcoded manager seed data", () => {
    const mockDbSrc = read(src("lib", "mockDb.ts"));
    expect(mockDbSrc).not.toMatch(/reception123/);
    expect(mockDbSrc).not.toMatch(/DEFAULT_MANAGERS/);
    expect(mockDbSrc).not.toMatch(/Marc Laurent/);
  });

  test("mockDb.ts does not contain DEFAULT_CARTS or DEFAULT_REQUESTS seed arrays", () => {
    const mockDbSrc = read(src("lib", "mockDb.ts"));
    expect(mockDbSrc).not.toMatch(/DEFAULT_CARTS/);
    expect(mockDbSrc).not.toMatch(/DEFAULT_REQUESTS/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D20 — AuthContext.tsx: DEFAULT_CONFIG_FALLBACK is module-level, not inside AuthProvider
// ─────────────────────────────────────────────────────────────────────────────
describe("D20 — AuthContext.tsx: DEFAULT_CONFIG_FALLBACK hoisted", () => {
  test("DEFAULT_CONFIG_FALLBACK function is not declared inside AuthProvider", () => {
    const authSrc = read(src("context", "AuthContext.tsx"));
    // CORRECT state: module-level constant, not a function inside component
    // BUG: function declared inside AuthProvider body → FAILS
    // Pattern: function declared between AuthProvider's opening { and closing }
    // Simple heuristic: if "function DEFAULT_CONFIG_FALLBACK" appears in source at all
    const hasFunctionDeclaration = /function DEFAULT_CONFIG_FALLBACK\s*\(/.test(authSrc);
    expect(hasFunctionDeclaration).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D21 — RegisterForm.tsx: No "Continue with Google" button
// ─────────────────────────────────────────────────────────────────────────────
describe("D21 — RegisterForm.tsx: misleading Google OAuth button", () => {
  test("RegisterForm.tsx does not contain 'Continue with Google' text", () => {
    const registerSrc = read(src("components", "RegisterForm.tsx"));
    // CORRECT state: no Google-branded OAuth button
    // BUG: "Continue with Google" button calling mock login → FAILS
    const hasContinueWithGoogle = /Continue with Google/i.test(registerSrc);
    expect(hasContinueWithGoogle).toBe(false);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// D22 — HotelOpsWorkspace.tsx: fleet battery bar must not use h-px
// ─────────────────────────────────────────────────────────────────────────────
describe("D22 — HotelOpsWorkspace.tsx: fleet battery bar uses accessible pattern", () => {
  test("fleet battery bar does not use h-px for the progress track", () => {
    const workspaceSrc = read(src("components", "HotelOpsWorkspace.tsx"));
    // Find the battery bar area — look for h-px in context of battery bar
    // CORRECT state: role="progressbar" with h-1.5 or similar visible height
    // BUG: h-px (1px) track with no ARIA role → FAILS
    const batteryAreaMatch = workspaceSrc.match(/BatteryIndicator[\s\S]{0,400}/);
    if (!batteryAreaMatch) {
      fail("Could not locate BatteryIndicator section in HotelOpsWorkspace.tsx");
      return;
    }
    const batteryArea = batteryAreaMatch[0];
    const usesHPx = /\bh-px\b/.test(batteryArea);
    expect(usesHPx).toBe(false);
  });

  test("fleet battery bar has role=progressbar", () => {
    const workspaceSrc = read(src("components", "HotelOpsWorkspace.tsx"));
    const batteryAreaMatch = workspaceSrc.match(/BatteryIndicator[\s\S]{0,800}/);
    if (!batteryAreaMatch) {
      fail("Could not locate BatteryIndicator section in HotelOpsWorkspace.tsx");
      return;
    }
    const batteryArea = batteryAreaMatch[0];
    // CORRECT state: role="progressbar" present
    // BUG: no ARIA role → FAILS
    const hasProgressbarRole = /role=["']progressbar["']/.test(batteryArea);
    expect(hasProgressbarRole).toBe(true);
  });
});
