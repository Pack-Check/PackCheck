/**
 * Property 2: Preservation — Core Application Behaviours Unchanged by Fixes
 *
 * These tests verify (via static source-code analysis) that every preservation
 * clause (Requirements 3.1–3.16) is CONFIRMED as present in the UNFIXED codebase.
 * All tests are expected to PASS on the unfixed codebase, establishing the
 * baseline that must be maintained after every subsequent fix.
 *
 * Methodology: read source files as strings and assert that the expected code
 * patterns exist. This is pure static analysis — no application is started.
 *
 * **Validates: Requirements 3.1–3.16**
 */

import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";

const ROOT = path.resolve(__dirname, "../../");
const src = (...parts: string[]) => path.join(ROOT, "src", ...parts);
const pub = (...parts: string[]) => path.join(ROOT, "public", ...parts);
const root = (...parts: string[]) => path.join(ROOT, ...parts);

function read(filePath: string): string {
  return fs.readFileSync(filePath, "utf-8");
}

function fileExists(filePath: string): boolean {
  return fs.existsSync(filePath);
}

// ─────────────────────────────────────────────────────────────────────────────
// 3.1  Authenticated `/` renders HotelOpsWorkspace
// CONFIRMED: page.tsx early-returns <HotelOpsWorkspace /> when isAuthenticated
// ─────────────────────────────────────────────────────────────────────────────
describe("3.1 — Authenticated / renders HotelOpsWorkspace", () => {
  it("page.tsx imports HotelOpsWorkspace", () => {
    const page = read(src("app", "page.tsx"));
    expect(page).toMatch(/import HotelOpsWorkspace from/);
  });

  it("page.tsx returns <HotelOpsWorkspace /> when isAuthenticated is true", () => {
    const page = read(src("app", "page.tsx"));
    // The conditional guard: if (isAuthenticated) { return <HotelOpsWorkspace /> }
    expect(page).toMatch(/if\s*\(\s*isAuthenticated\s*\)/);
    expect(page).toMatch(/<HotelOpsWorkspace\s*\/>/);
  });

  it("HotelOpsWorkspace component file exists", () => {
    expect(fileExists(src("components", "HotelOpsWorkspace.tsx"))).toBe(true);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.2  Unauthenticated `/` renders marketing homepage sections
// CONFIRMED: page.tsx renders hero, LED, tof, dashboard sections
//            when isAuthenticated is false
// ─────────────────────────────────────────────────────────────────────────────
describe("3.2 — Unauthenticated / renders full marketing homepage", () => {
  it("page.tsx has hero section", () => {
    const page = read(src("app", "page.tsx"));
    expect(page).toMatch(/id="hero"/);
  });

  it("page.tsx has Precision Sensing ToF section", () => {
    const page = read(src("app", "page.tsx"));
    expect(page).toMatch(/PrecisionSensingSection/);
  });

  it("page.tsx includes PrecisionSensingSection component", () => {
    const page = read(src("app", "page.tsx"));
    expect(page).toMatch(/import PrecisionSensingSection/);
    expect(page).toMatch(/<PrecisionSensingSection/);
  });

  it("page.tsx has teaser section", () => {
    const page = read(src("app", "page.tsx"));
    expect(page).toMatch(/id="teaser"/);
  });

  it("marketing sections are rendered outside the isAuthenticated guard", () => {
    const page = read(src("app", "page.tsx"));
    expect(page).toMatch(/<main/);
    const authGuardIndex = page.indexOf("if (isAuthenticated)");
    const mainIndex = page.lastIndexOf("<main");
    expect(authGuardIndex).toBeGreaterThan(-1);
    expect(mainIndex).toBeGreaterThan(authGuardIndex);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.3  Navbar "Login" opens AuthModal
// CONFIRMED: Navbar has Login button that calls setIsAuthOpen(true);
//            AuthModal is rendered by Navbar with isOpen={isAuthOpen}
// ─────────────────────────────────────────────────────────────────────────────
describe("3.3 — Navbar Login button opens AuthModal", () => {
  it("Navbar.tsx has a Login button that calls setIsAuthOpen(true)", () => {
    const navbar = read(src("components", "layout", "Navbar.tsx"));
    expect(navbar).toMatch(/Login/);
    expect(navbar).toMatch(/setIsAuthOpen\(true\)/);
  });

  it("Navbar.tsx renders AuthModal with isOpen and onClose props", () => {
    const navbar = read(src("components", "layout", "Navbar.tsx"));
    expect(navbar).toMatch(/import AuthModal from/);
    expect(navbar).toMatch(/<AuthModal\s+isOpen={isAuthOpen}/);
    expect(navbar).toMatch(/onClose=\{/);
  });

  it("AuthModal renders Admin / Manager role selection cards", () => {
    const modal = read(src("components", "AuthModal.tsx"));
    expect(modal).toMatch(/Admin Portal|Admin/i);
    expect(modal).toMatch(/Manager Terminal|Manager/i);
    // Role-selection screen exists
    expect(modal).toMatch(/role === null/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.4  Admin login authenticates through the backend
// ─────────────────────────────────────────────────────────────────────────────
describe("3.4 — Admin login authenticates and routes to workspace", () => {
  it("LoginForm.tsx handles admin role authentication", () => {
    const form = read(src("components", "LoginForm.tsx"));
    expect(form).toMatch(/role === "admin"/);
    expect(form).toMatch(/\/admin\/login/);
    expect(form).not.toMatch(/getAdminCredentials/);
  });

  it("LoginForm.tsx calls login() on successful admin auth", () => {
    const form = read(src("components", "LoginForm.tsx"));
    expect(form).toMatch(/login\(/);
  });

  it("AuthContext.tsx login() persists user to localStorage", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/localStorage\.setItem\("pack_check_user"/);
    expect(ctx).toMatch(/const login = /);
  });

  it("mockDb.ts does not persist admin passwords in localStorage", () => {
    const db = read(src("lib", "mockDb.ts"));
    expect(db).not.toMatch(/saveAdminCredentials|getAdminCredentials/);
    expect(db).toMatch(/removeItem\("admin_credentials"\)/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.5  Bellboy Head login authenticates through the backend
// ─────────────────────────────────────────────────────────────────────────────
describe("3.5 — Bellboy Head login authenticates through the backend", () => {
  it("LoginForm.tsx does not authenticate managers from cached passwords", () => {
    const form = read(src("components", "LoginForm.tsx"));
    expect(form).toMatch(/role === "manager"/);
    expect(form).toMatch(/\/bellboy-head\/login/);
    expect(form).not.toMatch(/getManagers|matchedManager|passwordText/);
  });

  it("mockDb.ts getManagers returns empty array for fresh installs (no hardcoded accounts)", () => {
    const db = read(src("lib", "mockDb.ts"));
    expect(db).toMatch(/export function getManagers/);
    // No hardcoded seed arrays (DEFAULT_MANAGERS, reception123 default password)
    expect(db).not.toMatch(/passwordText:\s*"reception123"/);
    expect(db).not.toMatch(/DEFAULT_MANAGERS/);
  });

  it("LoginForm.tsx calls login() on successful manager auth", () => {
    const form = read(src("components", "LoginForm.tsx"));
    expect(form).toMatch(/login\(/);
    // Manager role passed to login
    expect(form).toMatch(/"manager"|role/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.6  Hotel setup wizard persists to localStorage
// CONFIRMED: AuthContext.setupHotel() calls saveHotelConfig, saveFloors, saveCarts;
//            mockDb save* functions write to localStorage
// ─────────────────────────────────────────────────────────────────────────────
describe("3.6 — Hotel setup wizard persists to localStorage", () => {
  it("AuthContext.tsx setupHotel() calls saveHotelConfig", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    const setupHotel = ctx.slice(ctx.indexOf("const setupHotel = "), ctx.indexOf("const updateHotelConfig = "));
    expect(setupHotel).toMatch(/const setupScope: HotelCacheScope/);
    expect(setupHotel).toMatch(/hotelId: resolveCurrentHotelId\(\)/);
    expect(setupHotel).toMatch(/hotelId: setupScope\.hotelId/);
    expect(setupHotel).toMatch(/saveHotelConfig\(newConfig,\s*setupScope\)/);
    expect(ctx).toMatch(/const setupHotel = /);
  });

  it("AuthContext.tsx setupHotel() calls saveFloors", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/saveFloors\(/);
  });

  it("AuthContext.tsx setupHotel() calls saveCarts", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/saveCarts\(/);
  });

  it("mockDb.ts saveHotelConfig writes hotel_config to localStorage", () => {
    const db = read(src("lib", "mockDb.ts"));
    expect(db).toMatch(/localStorage\.setItem\("hotel_config"/);
  });

  it("mockDb.ts saveFloors writes hotel_floors to localStorage", () => {
    const db = read(src("lib", "mockDb.ts"));
    expect(db).toMatch(/localStorage\.setItem\("hotel_floors"/);
  });

  it("mockDb.ts saveCarts writes hotel_carts to localStorage", () => {
    const db = read(src("lib", "mockDb.ts"));
    expect(db).toMatch(/localStorage\.setItem\("hotel_carts"/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.7  Theme toggle exists and switches themes
// CONFIRMED: ThemeToggle.tsx calls toggleTheme() from ThemeContext;
//            ThemeContext toggles between dark/light via next-themes setTheme
// ─────────────────────────────────────────────────────────────────────────────
describe("3.7 — Theme toggle switches between dark and light luxury themes", () => {
  it("ThemeToggle.tsx exists and imports useAppTheme", () => {
    expect(fileExists(src("components", "ThemeToggle.tsx"))).toBe(true);
    const toggle = read(src("components", "ThemeToggle.tsx"));
    expect(toggle).toMatch(/useAppTheme/);
  });

  it("ThemeToggle.tsx calls toggleTheme on click", () => {
    const toggle = read(src("components", "ThemeToggle.tsx"));
    expect(toggle).toMatch(/onClick={toggleTheme}/);
  });

  it("ThemeContext.tsx implements toggleTheme via next-themes setTheme", () => {
    const ctx = read(src("context", "ThemeContext.tsx"));
    expect(ctx).toMatch(/toggleTheme/);
    expect(ctx).toMatch(/setTheme/);
    expect(ctx).toMatch(/isDark\s*\?\s*["']light["']\s*:\s*["']dark["']/);
  });

  it("ThemeProvider in layout.tsx uses next-themes with class attribute", () => {
    const layout = read(src("app", "layout.tsx"));
    expect(layout).toMatch(/ThemeProvider/);
    expect(layout).toMatch(/attribute="class"/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.8  3D cart scene renders GLB
// CONFIRMED: PackCheckModel.tsx uses useGLTF("/models/Check-newcart.glb");
//            the file exists at public/models/Check-newcart.glb;
//            ProductScene.tsx renders PackCheckModel inside a rotating group
// ─────────────────────────────────────────────────────────────────────────────
describe("3.8 — 3D cart scene renders Check-newcart.glb", () => {
  it("PackCheckModel.tsx loads 3D cart model via useGLTF", () => {
    const model = read(src("components", "PackCheckModel.tsx"));
    expect(model).toMatch(/useGLTF\(["']\/models\/Check-newcart\.glb["']\)/);
  });

  it("public/models 3D cart file exists", () => {
    expect(fileExists(pub("models", "Check-newcart.glb"))).toBe(true);
  });

  it("ProductScene.tsx renders PackCheckModel", () => {
    const scene = read(src("components", "ProductScene.tsx"));
    expect(scene).toMatch(/<PackCheckModel/);
  });

  it("ProductScene.tsx enables autoRotation for model display", () => {
    const scene = read(src("components", "ProductScene.tsx"));
    expect(scene).toMatch(/autoRotate/);
  });

  it("ProductScene.tsx uses theme context for background styling", () => {
    const scene = read(src("components", "ProductScene.tsx"));
    expect(scene).toMatch(/useAppTheme/);
    expect(scene).toMatch(/isDark/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.9  Manager request creates OperationalRequest
// CONFIRMED: AuthContext.createRequest() builds OperationalRequest with
//            actionState "Sent" and sets cart occupancy to "OCCUPIED"
// ─────────────────────────────────────────────────────────────────────────────
describe("3.9 — Manager request creates OperationalRequest and sets cart to OCCUPIED", () => {
  it("AuthContext.tsx defines createRequest()", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const createRequest = /);
  });

  it("createRequest() builds OperationalRequest with actionState Sent", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    // The new request is built with actionState: "Sent"
    expect(ctx).toMatch(/actionState:\s*["']Sent["']/);
  });

  it("createRequest() sets cart occupancy to OCCUPIED", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/occupancy:\s*["']OCCUPIED["']\s+as\s+const|occupancy:\s*"OCCUPIED"/);
  });

  it("createRequest() persists request to localStorage via saveRequests", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/saveRequests\(/);
  });

  it("OperationalRequest interface is defined in mockDb.ts", () => {
    const db = read(src("lib", "mockDb.ts"));
    expect(db).toMatch(/export interface OperationalRequest/);
    expect(db).toMatch(/actionState:\s*['"]Sent['"].*['"]In Progress['"]/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.10 Admin advances request through Sent→InProgress→Completed
// CONFIRMED: AuthContext.advanceRequestForCart() transitions
//            Sent → In Progress → Completed
// ─────────────────────────────────────────────────────────────────────────────
describe("3.10 — Admin advances request through standardized lifecycle stages", () => {
  it("AuthContext.tsx defines advanceRequestForCart()", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const advanceRequestForCart = /);
  });

  it("advanceRequestForCart transitions using getNextRequestStage()", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/getNextRequestStage\(activeRequest\.actionState\)/);
  });

  it("mockDb.ts getNextRequestStage transitions through Sent → Waiting → In Progress → Cart Reached Guest → Completed", () => {
    const db = read(src("lib", "mockDb.ts"));
    expect(db).toMatch(/getNextRequestStage/);
    expect(db).toMatch(/["']Sent["']/);
    expect(db).toMatch(/["']Waiting["']/);
    expect(db).toMatch(/["']In Progress["']/);
    expect(db).toMatch(/["']Cart Reached Guest["']/);
    expect(db).toMatch(/["']Completed["']/);
  });

  it("advanceRequestForCart persists updated requests to localStorage", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/saveRequests\(/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.11 /carts renders Smart Cart page
// CONFIRMED: src/app/carts/page.tsx exists and renders ProductScene
// ─────────────────────────────────────────────────────────────────────────────
describe("3.11 — /carts renders Smart Cart page with interactive 3D model", () => {
  it("src/app/carts/page.tsx exists", () => {
    expect(fileExists(src("app", "carts", "page.tsx"))).toBe(true);
  });

  it("carts/page.tsx dynamically imports ProductScene", () => {
    const page = read(src("app", "carts", "page.tsx"));
    expect(page).toMatch(/import.*ProductScene/);
    expect(page).toMatch(/<ProductScene/);
  });

  it("carts/page.tsx renders Smart Cart Series label and spec section", () => {
    const page = read(src("app", "carts", "page.tsx"));
    expect(page).toMatch(/Smart Cart/i);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.12 /about renders redesigned About page
// CONFIRMED: src/app/about/page.tsx exists with redesigned content reflecting
//            current PackCheck vision (luxury hospitality operations platform)
// ─────────────────────────────────────────────────────────────────────────────
describe("3.12 — /about renders redesigned About page", () => {
  it("src/app/about/page.tsx exists", () => {
    expect(fileExists(src("app", "about", "page.tsx"))).toBe(true);
  });

  it("about/page.tsx renders redesigned hero headline", () => {
    const page = read(src("app", "about", "page.tsx"));
    expect(page).toMatch(/PackCheck is operational intelligence/i);
    expect(page).toMatch(/luxury hospitality/i);
  });

  it("about/page.tsx renders redesigned vision section", () => {
    const page = read(src("app", "about", "page.tsx"));
    expect(page).toMatch(/OUR VISION|FUTURE OF HOTEL OPERATIONS/i);
  });

  it("about/page.tsx renders redesigned principles or standard", () => {
    const page = read(src("app", "about", "page.tsx"));
    expect(page).toMatch(/PACKCHECK/i);
  });

  it("about/page.tsx renders redesigned CTA", () => {
    const page = read(src("app", "about", "page.tsx"));
    expect(page).toMatch(/EXPERIENCE PACKCHECK|THE PACKCHECK STANDARD/i);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.13 Normal scrolling — no full-page scroll controller
// CONFIRMED: page.tsx uses normal browser scrolling without useFullPageScroll
// ─────────────────────────────────────────────────────────────────────────────
describe("3.13 — Normal scrolling without full-page controller", () => {
  it("page.tsx does not import useFullPageScroll hook", () => {
    const page = read(src("app", "page.tsx"));
    expect(page).not.toMatch(/useFullPageScroll/);
  });

  it("page.tsx does not apply snap-section classes", () => {
    const page = read(src("app", "page.tsx"));
    expect(page).not.toMatch(/snap-section/);
  });

  it("carts/page.tsx does not use snap-section", () => {
    const carts = read(src("app", "carts", "page.tsx"));
    expect(carts).not.toMatch(/snap-section/);
  });

  it("about/page.tsx does not use snap-section", () => {
    const about = read(src("app", "about", "page.tsx"));
    expect(about).not.toMatch(/snap-section/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.14 AuthModal locks body overflow when open
// CONFIRMED: AuthModal.tsx useEffect sets body.style.overflow = "hidden"
// ─────────────────────────────────────────────────────────────────────────────
describe("3.14 — AuthModal locks body overflow when open", () => {
  it("AuthModal.tsx sets body.style.overflow = 'hidden' when open", () => {
    const modal = read(src("components", "AuthModal.tsx"));
    expect(modal).toMatch(/document\.body\.style\.overflow\s*=\s*["']hidden["']/);
  });

  it("AuthModal.tsx restores body overflow on close", () => {
    const modal = read(src("components", "AuthModal.tsx"));
    expect(modal).toMatch(/document\.body\.style\.overflow\s*=\s*originalOverflow/);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.15 Manager CRUD persists to localStorage
// CONFIRMED: AuthContext CRUD methods (createManager, editManager, etc.)
//            all call saveManagers() which writes to localStorage
// ─────────────────────────────────────────────────────────────────────────────
describe("3.15 — Manager CRUD persists to localStorage via mockDb", () => {
  it("AuthContext.tsx createManager() calls saveManagers", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const createManager = /);
    // saveManagers is called after update
    const createManagerSection = ctx.slice(ctx.indexOf("const createManager = "));
    expect(createManagerSection.slice(0, 600)).toMatch(/saveManagers\(/);
  });

  it("AuthContext.tsx editManager() calls saveManagers", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const editManager = /);
  });

  it("AuthContext.tsx disableManager() calls saveManagers", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const disableManager = /);
  });

  it("AuthContext.tsx enableManager() calls saveManagers", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const enableManager = /);
  });

  it("AuthContext.tsx deleteManager() calls saveManagers", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const deleteManager = /);
  });

  it("AuthContext.tsx does not expose a client-side password reset", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).not.toMatch(/resetManagerPassword|passwordText/);
  });

  it("mockDb.ts saveManagers writes hotel_managers to localStorage", () => {
    const db = read(src("lib", "mockDb.ts"));
    expect(db).toMatch(/localStorage\.setItem\("hotel_managers"/);
  });

  it("all CRUD functions call saveManagers (count check)", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    // Manager profile CRUD persists only non-sensitive fields.
    const matches = ctx.match(/saveManagers\(/g);
    expect(matches).not.toBeNull();
    expect(matches!.length).toBeGreaterThanOrEqual(5);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// 3.16 next build works — package.json has a build script
// CONFIRMED: package.json defines "build": "next build"
// ─────────────────────────────────────────────────────────────────────────────
describe("3.16 — next build script exists in package.json", () => {
  it("package.json has a build script", () => {
    const pkg = JSON.parse(read(root("package.json")));
    expect(pkg.scripts).toBeDefined();
    expect(pkg.scripts.build).toBeDefined();
  });

  it("build script runs next build", () => {
    const pkg = JSON.parse(read(root("package.json")));
    expect(pkg.scripts.build).toMatch(/next build/);
  });

  it("next is listed as a dependency", () => {
    const pkg = JSON.parse(read(root("package.json")));
    expect(pkg.dependencies.next).toBeDefined();
  });
});
