import { describe, it, expect, beforeEach, afterEach } from "vitest";
import fs from "fs";
import path from "path";
import {
  AUTH_STORAGE_KEYS,
  clearAuthStorage,
  getAuthHotelId,
  getAuthHotelName,
  getAuthToken,
  persistAuthCredentials,
  restoreStoredAuthSession,
  syncAuthSessionStorage,
} from "../lib/authStorage";
import { clearOperationalCache, getCarts, saveCarts } from "../lib/mockDb";

const ROOT = path.resolve(__dirname, "../../");
const readSrc = (...parts: string[]) =>
  fs.readFileSync(path.join(ROOT, "src", ...parts), "utf-8");

function createMemoryStorage(): Storage & { reset: () => void } {
  const store = new Map<string, string>();
  return {
    get length() {
      return store.size;
    },
    clear() {
      store.clear();
    },
    getItem(key: string) {
      return store.has(key) ? store.get(key)! : null;
    },
    key(index: number) {
      return Array.from(store.keys())[index] ?? null;
    },
    removeItem(key: string) {
      store.delete(key);
    },
    setItem(key: string, value: string) {
      store.set(key, String(value));
    },
    reset() {
      store.clear();
    },
  };
}

describe("Issue #32 — Remember terminal selection during login", () => {
  let localMock: ReturnType<typeof createMemoryStorage>;
  let sessionMock: ReturnType<typeof createMemoryStorage>;

  beforeEach(() => {
    localMock = createMemoryStorage();
    sessionMock = createMemoryStorage();
    Object.defineProperty(globalThis, "window", {
      value: globalThis,
      configurable: true,
      writable: true,
    });
    Object.defineProperty(globalThis, "localStorage", {
      value: localMock,
      configurable: true,
      writable: true,
    });
    Object.defineProperty(globalThis, "sessionStorage", {
      value: sessionMock,
      configurable: true,
      writable: true,
    });
  });

  afterEach(() => {
    delete (globalThis as Record<string, unknown>).localStorage;
    delete (globalThis as Record<string, unknown>).sessionStorage;
  });

  it("persists auth data in localStorage when rememberMe is checked and clears sessionStorage", () => {
    // Seed stale unchecked session
    sessionMock.setItem("pack_check_token", "old-session-jwt");
    sessionMock.setItem("pack_check_user", JSON.stringify({ id: "old", name: "Old", role: "manager" }));
    sessionMock.setItem("pack_check_hotel_id", "99");
    sessionMock.setItem("pack_check_hotel_name", "Old Hotel");

    persistAuthCredentials(
      { token: "jwt-remembered", hotelId: 12, hotelName: "Grand Palace" },
      true
    );
    syncAuthSessionStorage(
      {
        userJson: JSON.stringify({ id: "admin@grand.com", name: "Admin", role: "admin" }),
        hotelId: 12,
        hotelName: "Grand Palace",
      },
      true
    );

    expect(localMock.getItem("pack_check_token")).toBe("jwt-remembered");
    expect(localMock.getItem("pack_check_hotel_id")).toBe("12");
    expect(localMock.getItem("pack_check_hotel_name")).toBe("Grand Palace");
    expect(JSON.parse(localMock.getItem("pack_check_user")!)).toMatchObject({
      id: "admin@grand.com",
      role: "admin",
    });

    for (const key of AUTH_STORAGE_KEYS) {
      expect(sessionMock.getItem(key)).toBeNull();
    }

    // Reopening browser (new empty sessionStorage) still restores remembered user
    sessionMock.reset();
    const restored = restoreStoredAuthSession();
    expect(restored.remembered).toBe(true);
    expect(restored.hotelIdRaw).toBe("12");
    expect(restored.hotelName).toBe("Grand Palace");
    expect(JSON.parse(restored.userJson!)).toMatchObject({ id: "admin@grand.com" });
  });

  it("persists auth data in sessionStorage when rememberMe is unchecked and clears localStorage", () => {
    // Seed stale remembered session
    localMock.setItem("pack_check_token", "old-local-jwt");
    localMock.setItem("pack_check_user", JSON.stringify({ id: "old", name: "Old", role: "admin" }));
    localMock.setItem("pack_check_hotel_id", "1");
    localMock.setItem("pack_check_hotel_name", "Old Remembered");

    persistAuthCredentials(
      { token: "jwt-session-only", hotelId: 24, hotelName: "Harbor Inn" },
      false
    );
    syncAuthSessionStorage(
      {
        userJson: JSON.stringify({ id: "BBH-1", name: "Manager", role: "manager" }),
        hotelId: 24,
        hotelName: "Harbor Inn",
      },
      false
    );

    expect(sessionMock.getItem("pack_check_token")).toBe("jwt-session-only");
    expect(sessionMock.getItem("pack_check_hotel_id")).toBe("24");
    expect(sessionMock.getItem("pack_check_hotel_name")).toBe("Harbor Inn");
    expect(JSON.parse(sessionMock.getItem("pack_check_user")!)).toMatchObject({
      id: "BBH-1",
      role: "manager",
    });

    for (const key of AUTH_STORAGE_KEYS) {
      expect(localMock.getItem(key)).toBeNull();
    }

    // Reloading in the same browser session restores from sessionStorage
    const restored = restoreStoredAuthSession();
    expect(restored.remembered).toBe(false);
    expect(restored.hotelIdRaw).toBe("24");
    expect(restored.hotelName).toBe("Harbor Inn");
    expect(getAuthToken()).toBe("jwt-session-only");
    expect(getAuthHotelId()).toBe("24");
    expect(getAuthHotelName()).toBe("Harbor Inn");

    // Operational cache scoping still works for session-only logins
    saveCarts([
      {
        id: "CRT-01",
        name: "CRT-01",
        floor: 2,
        status: "Active",
        occupancy: "AVAILABLE",
        currentTask: "Ready for dispatch",
      },
    ]);
    expect(getCarts().map((c) => c.id)).toEqual(["CRT-01"]);

    // Ending browser session (clearing sessionStorage) logs out
    sessionMock.reset();
    expect(restoreStoredAuthSession().userJson).toBeNull();
    expect(getAuthToken()).toBeNull();
  });

  it("logout clears auth and hotel-scoped keys from both localStorage and sessionStorage", () => {
    for (const storage of [localMock, sessionMock]) {
      storage.setItem("pack_check_token", "tok");
      storage.setItem("pack_check_user", JSON.stringify({ id: "u", name: "U", role: "admin" }));
      storage.setItem("pack_check_hotel_id", "5");
      storage.setItem("pack_check_hotel_name", "Hotel Five");
    }

    clearOperationalCache();
    clearAuthStorage();

    for (const key of AUTH_STORAGE_KEYS) {
      expect(localMock.getItem(key)).toBeNull();
      expect(sessionMock.getItem(key)).toBeNull();
    }
  });

  it("LoginForm and AuthContext wire rememberMe end-to-end", () => {
    const loginForm = readSrc("components", "LoginForm.tsx");
    const authContext = readSrc("context", "AuthContext.tsx");

    expect(loginForm).toMatch(/persistAuthCredentials\([\s\S]*?rememberMe\s*\)/);
    expect(loginForm).toMatch(/login\([\s\S]*?rememberMe\s*\)/);
    expect(authContext).toMatch(/rememberMe\?: boolean/);
    expect(authContext).toMatch(/restoreStoredAuthSession\(\)/);
    expect(authContext).toMatch(/syncAuthSessionStorage\(/);
    expect(authContext).toMatch(/clearAuthStorage\(\)/);
  });
});
