import { describe, it, expect, beforeEach, afterEach } from "vitest";
import fs from "fs";
import path from "path";
import {
  applyCartSyncOutcome,
  fetchRegisteredCarts,
  reconcileSyncedCarts,
  type RegisteredCartRecord,
} from "../lib/cartStatus";
import { getCarts, saveCarts, type Cart } from "../lib/mockDb";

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

const CACHED_CARTS: Cart[] = [
  {
    id: "CRT-01",
    name: "CRT-01",
    floor: 2,
    status: "Active",
    occupancy: "AVAILABLE",
    currentTask: "Ready for dispatch",
  },
  {
    id: "CRT-02",
    name: "CRT-02",
    floor: 4,
    status: "Maintenance",
    occupancy: "AVAILABLE",
    currentTask: "Maintenance review",
  },
];

describe("Issue #49 — Preserve cached carts on /packcheck/carts sync failure", () => {
  beforeEach(() => {
    installLocalStorageMock();
    localStorage.setItem("pack_check_hotel_id", "1");
    localStorage.setItem("pack_check_hotel_name", "Alpha Hotel");
    saveCarts(CACHED_CARTS);
  });

  afterEach(() => {
    delete (globalThis as Record<string, unknown>).localStorage;
  });

  it("preserves cached and in-memory carts when fetch rejects due to network failure", async () => {
    let registeredCarts: RegisteredCartRecord[] = [];
    let registeredCartsLoaded = false;
    let inMemoryCarts: Cart[] = [...CACHED_CARTS];
    let syncError = false;
    let reconciled = false;

    const outcome = await fetchRegisteredCarts({
      url: "https://api.example.test/packcheck/carts",
      token: "jwt-token",
      fetchImpl: async () => {
        throw new Error("Network unavailable");
      },
    });

    applyCartSyncOutcome(outcome, {
      onSuccess: (carts) => {
        syncError = false;
        registeredCarts = carts;
        registeredCartsLoaded = true;
        inMemoryCarts = reconcileSyncedCarts(registeredCarts, new Map(), inMemoryCarts, true);
        saveCarts(inMemoryCarts);
        reconciled = true;
      },
      onFailure: () => {
        syncError = true;
      },
    });

    expect(outcome).toEqual({ ok: false, carts: null });
    expect(syncError).toBe(true);
    expect(registeredCartsLoaded).toBe(false);
    expect(reconciled).toBe(false);
    expect(inMemoryCarts.map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
    expect(getCarts().map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
  });

  it("preserves cached and in-memory carts on non-2xx HTTP response", async () => {
    let registeredCartsLoaded = false;
    let inMemoryCarts: Cart[] = [...CACHED_CARTS];
    let failureStatus: number | undefined;
    let reconciled = false;

    const outcome = await fetchRegisteredCarts({
      url: "https://api.example.test/packcheck/carts",
      token: "jwt-token",
      fetchImpl: async () =>
        new Response(JSON.stringify({ message: "Server error" }), {
          status: 500,
          headers: { "Content-Type": "application/json" },
        }),
    });

    applyCartSyncOutcome(outcome, {
      onSuccess: (carts) => {
        registeredCartsLoaded = true;
        inMemoryCarts = reconcileSyncedCarts(carts, new Map(), inMemoryCarts, true);
        saveCarts(inMemoryCarts);
        reconciled = true;
      },
      onFailure: (status) => {
        failureStatus = status;
      },
    });

    expect(outcome).toEqual({ ok: false, carts: null, status: 500 });
    expect(failureStatus).toBe(500);
    expect(registeredCartsLoaded).toBe(false);
    expect(reconciled).toBe(false);
    expect(inMemoryCarts.map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
    expect(getCarts().map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
  });

  it("preserves cached and in-memory carts on invalid non-array 2xx payload", async () => {
    let registeredCartsLoaded = false;
    let inMemoryCarts: Cart[] = [...CACHED_CARTS];
    let syncError = false;

    const outcome = await fetchRegisteredCarts({
      url: "https://api.example.test/packcheck/carts",
      token: "jwt-token",
      fetchImpl: async () =>
        new Response(JSON.stringify({ error: "unexpected object" }), {
          status: 200,
          headers: { "Content-Type": "application/json" },
        }),
    });

    applyCartSyncOutcome(outcome, {
      onSuccess: (carts) => {
        registeredCartsLoaded = true;
        inMemoryCarts = reconcileSyncedCarts(carts, new Map(), inMemoryCarts, true);
        saveCarts(inMemoryCarts);
      },
      onFailure: () => {
        syncError = true;
      },
    });

    expect(outcome).toEqual({ ok: false, carts: null, status: 200 });
    expect(syncError).toBe(true);
    expect(registeredCartsLoaded).toBe(false);
    expect(inMemoryCarts.map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
    expect(getCarts().map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
  });

  it.each([
    { description: "an entry without a cartId", payload: [{}] },
    { description: "a null entry", payload: [null] },
    { description: "a blank cartId", payload: [{ cartId: "   " }] },
    { description: "an unsupported mode", payload: [{ cartId: "CRT-03", mode: "BROKEN" }] },
    {
      description: "a malformed entry mixed with a valid cart",
      payload: [{ cartId: "CRT-03" }, {}],
    },
  ])("preserves cached carts when the 2xx response contains $description", async ({ payload }) => {
    let registeredCartsLoaded = false;
    let inMemoryCarts: Cart[] = [...CACHED_CARTS];
    let syncError = false;

    const outcome = await fetchRegisteredCarts({
      url: "https://api.example.test/packcheck/carts",
      token: "jwt-token",
      fetchImpl: async () =>
        new Response(JSON.stringify(payload), {
          status: 200,
          headers: { "Content-Type": "application/json" },
        }),
    });

    applyCartSyncOutcome(outcome, {
      onSuccess: (carts) => {
        registeredCartsLoaded = true;
        inMemoryCarts = reconcileSyncedCarts(carts, new Map(), inMemoryCarts, true);
        saveCarts(inMemoryCarts);
      },
      onFailure: () => {
        syncError = true;
      },
    });

    expect(outcome).toEqual({ ok: false, carts: null, status: 200 });
    expect(syncError).toBe(true);
    expect(registeredCartsLoaded).toBe(false);
    expect(inMemoryCarts.map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
    expect(getCarts().map((c) => c.id)).toEqual(["CRT-01", "CRT-02"]);
  });

  it("clears carts normally when server returns a valid empty 2xx array", async () => {
    let registeredCartsLoaded = false;
    let inMemoryCarts: Cart[] = [...CACHED_CARTS];
    let syncError = true;

    const outcome = await fetchRegisteredCarts({
      url: "https://api.example.test/packcheck/carts",
      token: "jwt-token",
      fetchImpl: async () =>
        new Response(JSON.stringify([]), {
          status: 200,
          headers: { "Content-Type": "application/json" },
        }),
    });

    applyCartSyncOutcome(outcome, {
      onSuccess: (carts) => {
        syncError = false;
        registeredCartsLoaded = true;
        inMemoryCarts = reconcileSyncedCarts(carts, new Map(), inMemoryCarts, true);
        saveCarts(inMemoryCarts);
      },
      onFailure: () => {
        syncError = true;
      },
    });

    expect(outcome).toEqual({ ok: true, carts: [], status: 200 });
    expect(syncError).toBe(false);
    expect(registeredCartsLoaded).toBe(true);
    expect(inMemoryCarts).toEqual([]);
    expect(getCarts()).toEqual([]);
  });

  it("reconciles carts normally when server returns a valid 2xx cart list", async () => {
    let registeredCartsLoaded = false;
    let inMemoryCarts: Cart[] = [...CACHED_CARTS];
    let syncError = true;

    const outcome = await fetchRegisteredCarts({
      url: "https://api.example.test/packcheck/carts",
      token: "jwt-token",
      fetchImpl: async () =>
        new Response(
          JSON.stringify([
            { cartId: "CRT-01", mode: "MAINTENANCE" },
            { cartId: "CRT-03", mode: "ACTIVE" },
          ]),
          {
            status: 200,
            headers: { "Content-Type": "application/json" },
          }
        ),
    });

    const liveStatus = new Map<string, Record<string, unknown>>([
      ["CRT-01", { floor: 5, taskStatus: "IDLE", occupancy: "EMPTY", battery: 82 }],
    ]);

    applyCartSyncOutcome(outcome, {
      onSuccess: (carts) => {
        syncError = false;
        registeredCartsLoaded = true;
        inMemoryCarts = reconcileSyncedCarts(carts, liveStatus, inMemoryCarts, true);
        saveCarts(inMemoryCarts);
      },
      onFailure: () => {
        syncError = true;
      },
    });

    expect(outcome.ok).toBe(true);
    expect(syncError).toBe(false);
    expect(registeredCartsLoaded).toBe(true);
    expect(inMemoryCarts.map((c) => c.id)).toEqual(["CRT-01", "CRT-03"]);
    expect(inMemoryCarts[0]).toMatchObject({
      id: "CRT-01",
      floor: 5,
      status: "Maintenance",
      battery: 82,
    });
    expect(getCarts().map((c) => c.id)).toEqual(["CRT-01", "CRT-03"]);
  });

  it("AuthContext delegates /packcheck/carts sync to fetchRegisteredCarts and preserves cache on failure", () => {
    const authContext = readSrc("context", "AuthContext.tsx");
    const failureHandler = authContext.match(/onFailure: \(status\) => \{([\s\S]*?)\n          \},/)?.[1] ?? "";

    expect(authContext).toMatch(/fetchRegisteredCarts\(\{/);
    expect(authContext).toMatch(/applyCartSyncOutcome\(outcome,\s*\{/);
    expect(authContext).toMatch(/setCartSyncError\(true\)/);
    expect(authContext).toMatch(/setCartSyncError\(false\)/);
    expect(authContext).toMatch(/cartSyncError:\s*boolean/);
    expect(authContext).toMatch(/cachedCarts\.map\(\(cart\) => \(\{\s*cartId: cart\.id,\s*mode: cart\.status === "Maintenance" \? "MAINTENANCE" : "ACTIVE"/);
    expect(failureHandler).toMatch(/registeredCartsLoaded = true;\s*refreshLiveCartStatuses\(\);\s*reconcileRegisteredCarts\(\);/);
    expect(authContext).not.toMatch(/\.catch\(\(\)\s*=>\s*\{\s*if \(!activeSession\) return;\s*registeredCarts = \[\];/);
  });
});
