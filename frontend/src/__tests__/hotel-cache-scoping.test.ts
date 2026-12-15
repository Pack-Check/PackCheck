import { describe, it, expect, beforeEach, afterEach } from "vitest";
import fs from "fs";
import path from "path";
import {
  clearOperationalCache,
  getCarts,
  getFloors,
  getHotelConfig,
  getManagers,
  getRequests,
  isSameHotelScope,
  saveCarts,
  saveFloors,
  saveHotelConfig,
  saveManagers,
  saveRequests,
  type Cart,
} from "../lib/mockDb";
import { reconcileSyncedCarts } from "../lib/cartStatus";

const ROOT = path.resolve(__dirname, "../../");
const readSrc = (...parts: string[]) =>
  fs.readFileSync(path.join(ROOT, "src", ...parts), "utf-8");

function installLocalStorageMock() {
  const store = new Map<string, string>();
  const mockStorage: Storage = {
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
  };

  Object.defineProperty(globalThis, "window", {
    value: globalThis,
    configurable: true,
    writable: true,
  });
  Object.defineProperty(globalThis, "localStorage", {
    value: mockStorage,
    configurable: true,
    writable: true,
  });
  return store;
}

describe("Issue #31 — Hotel-scoped operational caching", () => {
  beforeEach(() => {
    installLocalStorageMock();
  });

  afterEach(() => {
    delete (globalThis as Record<string, unknown>).localStorage;
  });

  it("isolates carts, requests, floors, managers, and config per hotel scope", () => {
    const hotelA = { hotelId: 1, hotelName: "Alpha Hotel" };
    const hotelB = { hotelId: 2, hotelName: "Beta Hotel" };

    localStorage.setItem("pack_check_hotel_id", "1");
    localStorage.setItem("pack_check_hotel_name", "Alpha Hotel");

    saveHotelConfig({
      hotelId: 1,
      hotelName: "Alpha Hotel",
      city: "Mumbai",
      state: "MH",
      country: "IN",
      areaCode: "400001",
      floorsCount: 5,
      cartsCount: 1,
      setupCompleted: true,
      isConfigured: true,
    });
    saveCarts([
      {
        id: "CRT-01",
        name: "CRT-01",
        floor: 3,
        status: "Active",
        occupancy: "AVAILABLE",
        currentTask: "Ready for dispatch",
      },
    ]);
    saveFloors([{ id: "FLR-3", floorNumber: 3 }]);
    const managerWithSecrets = {
      id: "BBH-A01",
      name: "Alpha Lead",
      status: "Active" as const,
      passwordText: "manager-password",
      phoneNumber: "+1-555-0100",
    };
    saveManagers([managerWithSecrets]);
    const requestWithSecrets = {
      id: "REQ-A1",
      managerId: "BBH-A01",
      managerName: "Alpha Lead",
      title: "Alpha Request",
      description: "Floor 3, Room 301",
      status: "Pending" as const,
      date: "2026-12-15 10:00",
      floor: 3,
      cartId: "CRT-01",
      reason: "Luggage",
      actionState: "Sent" as const,
      reqFloor: 3,
      reqRoom: "301",
      password: "request-password",
      phoneNumber: "+1-555-0101",
    };
    saveRequests([requestWithSecrets]);

    const cachedManager = localStorage.getItem("packcheck_cache:hotel:1:managers") || "";
    const cachedRequest = localStorage.getItem("packcheck_cache:hotel:1:requests") || "";
    expect(cachedManager).not.toContain("manager-password");
    expect(cachedManager).not.toContain("+1-555-0100");
    expect(cachedRequest).not.toContain("request-password");
    expect(cachedRequest).not.toContain("+1-555-0101");

    // Switch active session to Hotel B
    localStorage.setItem("pack_check_hotel_id", "2");
    localStorage.setItem("pack_check_hotel_name", "Beta Hotel");

    expect(getCarts()).toEqual([]);
    expect(getFloors()).toEqual([]);
    expect(getManagers()).toEqual([]);
    expect(getRequests()).toEqual([]);
    expect(getHotelConfig().hotelName).toBe("");

    // Switching back to Hotel A reads only Hotel A's scoped data
    expect(getCarts(hotelA).map((c) => c.id)).toEqual(["CRT-01"]);
    expect(getManagers(hotelA)).toEqual([
      { id: "BBH-A01", name: "Alpha Lead", status: "Active" },
    ]);
    expect(getRequests(hotelA).map((r) => r.id)).toEqual(["REQ-A1"]);
    expect(getCarts(hotelB)).toEqual([]);
    expect(isSameHotelScope(hotelA, hotelB)).toBe(false);
    expect(isSameHotelScope(hotelA, { hotelId: 1, hotelName: "Alpha Hotel" })).toBe(true);
  });

  it("clears active operational cache on logout while preserving auth token handling boundary", () => {
    localStorage.setItem("pack_check_hotel_id", "1");
    localStorage.setItem("pack_check_hotel_name", "Alpha Hotel");
    localStorage.setItem("pack_check_user", JSON.stringify({ id: "a@h.com", name: "Admin", role: "admin" }));
    localStorage.setItem("admin_credentials", JSON.stringify({ email: "admin@example.com", passwordText: "admin-password" }));
    localStorage.setItem("packcheck_cache:hotel:1:managers", JSON.stringify([
      { id: "BBH-A01", name: "Alpha Lead", status: "Active", passwordText: "legacy-password", phoneNumber: "+1-555-0100" },
    ]));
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
    saveFloors([{ id: "FLR-2", floorNumber: 2 }]);

    clearOperationalCache();

    expect(localStorage.getItem("hotel_carts")).toBeNull();
    expect(localStorage.getItem("hotel_floors")).toBeNull();
    expect(localStorage.getItem("hotel_managers")).toBeNull();
    expect(localStorage.getItem("hotel_requests")).toBeNull();
    expect(localStorage.getItem("hotel_config")).toBeNull();
    expect(localStorage.getItem("pack_check_hotel_id")).toBeNull();
    expect(localStorage.getItem("pack_check_hotel_name")).toBeNull();
    expect(localStorage.getItem("pack_check_user")).toBeNull();
    expect(localStorage.getItem("admin_credentials")).toBeNull();
    expect(localStorage.getItem("packcheck_cache:hotel:1:managers")).not.toContain("legacy-password");
    expect(localStorage.getItem("packcheck_cache:hotel:1:managers")).not.toContain("+1-555-0100");
    expect(getCarts()).toEqual([]);
    expect(getFloors()).toEqual([]);
  });

  it("reconcileSyncedCarts replaces stale cached carts instead of merging cross-hotel state", () => {
    const staleHotelACarts: Cart[] = [
      {
        id: "CRT-01",
        name: "CRT-01",
        floor: 5,
        status: "Maintenance",
        occupancy: "OCCUPIED",
        currentTask: "IN_PROGRESS",
        battery: 12,
      },
      {
        id: "CRT-99",
        name: "CRT-99",
        floor: 4,
        status: "Active",
        occupancy: "AVAILABLE",
        currentTask: "Ready for dispatch",
      },
    ];

    const hotelBRegistered = [
      { cartId: "CRT-01", mode: "ACTIVE" },
      { cartId: "CRT-02", mode: "ACTIVE" },
    ];

    const synced = reconcileSyncedCarts(
      hotelBRegistered,
      new Map(),
      staleHotelACarts,
      false
    );

    expect(synced.map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
    expect(synced[0]).toMatchObject({
      id: "CRT-01",
      floor: 1,
      status: "Active",
      occupancy: "AVAILABLE",
      currentTask: "Ready for dispatch",
      battery: 100,
    });
  });

  it("AuthContext and LoginForm isolate hotel sessions and clear cached state on logout", () => {
    const authContext = readSrc("context", "AuthContext.tsx");
    const loginForm = readSrc("components", "LoginForm.tsx");

    expect(authContext).toMatch(/clearOperationalCache\(\)/);
    expect(authContext).toMatch(/clearActiveOperationalKeys\(\)/);
    expect(authContext).toMatch(/!isSameHotelScope\(prevScope, nextScope\)/);
    expect(authContext).toMatch(/reconcileSyncedCarts\(/);
    expect(authContext).not.toMatch(/DEFAULT_ROYAL_RITIS_HOTEL_DATA/);
    expect(loginForm).not.toMatch(/updateHotelConfig\(/);
    expect(loginForm).not.toMatch(/passwordText/);
    expect(loginForm).not.toMatch(/getAdminCredentials|getManagers/);
  });
});
