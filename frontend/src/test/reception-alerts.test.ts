import { describe, it, expect, vi } from "vitest";
import fs from "fs";
import path from "path";
import type { OperationalRequest } from "../lib/mockDb";
import type { HotelFloorsMap } from "../lib/hotelData";
import {
  createAliasCoordinator,
  createHotelRequestsSnapshotHandler,
  findChangedPendingGuestRequests,
  getRoomMuteKey,
  hasRequestAlertChanged,
  isAlertablePendingRequest,
  mergeAliasRequests,
  processReceptionNotificationEvent,
  syncAlertedRequestsCache,
} from "../lib/receptionAlerts";

const ROOT = path.resolve(__dirname, "../../");
const src = (...parts: string[]) => path.join(ROOT, "src", ...parts);

function read(filePath: string): string {
  return fs.readFileSync(filePath, "utf-8");
}

function makeRequest(overrides: Partial<OperationalRequest> = {}): OperationalRequest {
  return {
    id: "RR-1-101",
    managerId: "RECEPTION",
    managerName: "Reception Desk",
    title: "Checkout Only",
    description: "room101 (Floor 1): Checkout Only. MiniBar: no",
    status: "Pending",
    date: "2026-11-28 12:00",
    floor: 1,
    cartId: "",
    reason: "Checkout Only",
    actionState: "Sent",
    reqFloor: 1,
    reqRoom: "room101",
    requestType: "Checkout Only",
    miniBar: "no",
    ...overrides,
  };
}

/** Builds a two-alias coordinator harness with isolated shared state. */
function setupAliasHarness(
  sourceCount: number,
  clearingRooms?: Map<string, number>,
  currentTime = { value: 1_000_000 }
) {
  let stored: OperationalRequest[] = [];
  const stateHistory: OperationalRequest[][] = [];
  const alerts: OperationalRequest[] = [];

  const coordinator = createAliasCoordinator({
    sourceCount,
    saveRequests: (next) => { stored = next; },
    setRequestsState: (next) => { stateHistory.push([...next]); },
    clearingRooms,
    onAlert: (req) => { alerts.push(req); },
    now: () => currentTime.value,
  });

  const handlers = Array.from({ length: sourceCount }, (_, i) =>
    coordinator.createAliasHandler(i)
  );

  return {
    handlers,
    getStored: () => stored,
    stateHistory,
    alerts,
    time: currentTime,
  };
}

/** Minimal populated HotelFloorsMap for a floor/room. */
function floorMap(
  rooms: Array<{ room: string; floor?: number; request?: string; minibar?: string }>
): HotelFloorsMap {
  const result: HotelFloorsMap = {};
  for (const { room, floor = 1, request = "Checkout Only", minibar = "no" } of rooms) {
    const floorKey = `Floor ${floor}`;
    result[floorKey] = result[floorKey] ?? {};
    result[floorKey]![room] = { Floor: floor, Request: request, MiniBar: minibar };
  }
  return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// Core filtering helpers
// ─────────────────────────────────────────────────────────────────────────────

describe("Issue #11 — Reception alert filtering & deduplication helpers", () => {
  it("accepts only active non-empty Pending guest requests", () => {
    expect(isAlertablePendingRequest(makeRequest())).toBe(true);
    expect(isAlertablePendingRequest(makeRequest({ status: "Completed" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ status: "Cancelled" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ title: "" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ title: "No Active Request" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ requestType: "No Active Request" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ title: "No active order" }))).toBe(false);
  });

  it("respects room mute windows when filtering changed pending guest requests", () => {
    const req = makeRequest({ reqFloor: 2, floor: 2, reqRoom: "room204" });
    const muteKey = getRoomMuteKey(req);
    const now = 1_000_000;
    const clearingRooms = new Map<string, number>([[muteKey, now + 5_000]]);

    expect(findChangedPendingGuestRequests([req], [], clearingRooms, now)).toEqual([]);
    expect(findChangedPendingGuestRequests([req], [], clearingRooms, now + 6_000)).toEqual([req]);
  });

  it("triggers exactly one chime, toast, and popup per new or updated guest request via exported dispatcher", () => {
    const playChime = vi.fn();
    const showToast = vi.fn();
    const setPopup = vi.fn();
    const alerted = new Map<string, OperationalRequest>();

    const trigger = (req: OperationalRequest) =>
      processReceptionNotificationEvent(req, alerted, (alertReq) => {
        playChime();
        setPopup(alertReq);
        showToast(alertReq.id);
      });

    const created = makeRequest({ id: "RR-1-105", reqRoom: "room105", title: "Checkout Only" });
    expect(trigger(created)).toBe(true);
    syncAlertedRequestsCache([created], alerted);
    expect(trigger({ ...created })).toBe(false);

    expect(playChime).toHaveBeenCalledTimes(1);

    const updated = makeRequest({ id: "RR-1-105", reqRoom: "room105", title: "Checkout Only", miniBar: "yes" });
    expect(trigger(updated)).toBe(true);
    syncAlertedRequestsCache([updated], alerted);
    expect(trigger({ ...updated })).toBe(false);

    expect(playChime).toHaveBeenCalledTimes(2);

    const completed = makeRequest({ id: "RR-1-105", reqRoom: "room105", status: "Completed", title: "No Active Request" });
    syncAlertedRequestsCache([completed], alerted);
    expect(trigger(completed)).toBe(false);

    const reopened = makeRequest({ id: "RR-1-105", reqRoom: "room105", status: "Pending", title: "Checkout Only" });
    expect(trigger(reopened)).toBe(true);
    expect(playChime).toHaveBeenCalledTimes(3);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// mergeAliasRequests
// ─────────────────────────────────────────────────────────────────────────────

describe("mergeAliasRequests", () => {
  it("deduplicates requests by ID and keeps Pending over Completed for the same ID", () => {
    const pending = makeRequest({ id: "RR-1-101", status: "Pending", date: "2026-11-28 10:00" });
    const completed = makeRequest({ id: "RR-1-101", status: "Completed", date: "2026-11-28 09:00" });

    const merged = mergeAliasRequests([completed], [pending]);
    expect(merged).toHaveLength(1);
    expect(merged[0]!.status).toBe("Pending");
  });

  it("when statuses are equal keeps the newer date", () => {
    const older = makeRequest({ id: "RR-1-101", status: "Pending", date: "2026-11-28 09:00" });
    const newer = makeRequest({ id: "RR-1-101", status: "Pending", date: "2026-11-28 10:00" });

    const merged = mergeAliasRequests([older], [newer]);
    expect(merged).toHaveLength(1);
    expect(merged[0]!.date).toBe("2026-11-28 10:00");
  });

  it("retains requests unique to each source", () => {
    const r1 = makeRequest({ id: "RR-1-101" });
    const r2 = makeRequest({ id: "RR-1-102", reqRoom: "room102" });

    const merged = mergeAliasRequests([r1], [r2]);
    expect(merged).toHaveLength(2);
    expect(merged.map((r) => r.id).sort()).toEqual(["RR-1-101", "RR-1-102"]);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// Single-source handler (createHotelRequestsSnapshotHandler) baseline & updates
// ─────────────────────────────────────────────────────────────────────────────

describe("Issue #11 — Exported createHotelRequestsSnapshotHandler baseline & updates", () => {
  function setupHandlerHarness(initialRequests: OperationalRequest[] = [], clearingRooms?: Map<string, number>) {
    let stored = initialRequests;
    const stateHistory: OperationalRequest[][] = [];
    const alerts: OperationalRequest[] = [];
    let currentTime = 1_000_000;

    const createListenerHandler = () =>
      createHotelRequestsSnapshotHandler({
        getPrevRequests: () => stored,
        saveRequests: (next) => { stored = next; },
        setRequestsState: (next) => { stateHistory.push(next); },
        clearingRooms,
        onAlert: (req) => { alerts.push(req); },
        now: () => currentTime,
      });

    return {
      createListenerHandler,
      getStored: () => stored,
      stateHistory,
      alerts,
      setTime: (t: number) => { currentTime = t; },
    };
  }

  it("a. null and empty snapshots clear stale local request state and dispatch no alerts", () => {
    const stale = makeRequest({ id: "RR-9-901", reqFloor: 9, floor: 9, reqRoom: "room901" });

    const harness = setupHandlerHarness([stale]);
    const handle = harness.createListenerHandler();
    handle(null);
    expect(harness.getStored()).toEqual([]);
    expect(harness.stateHistory[0]).toEqual([]);
    expect(harness.alerts).toEqual([]);

    const harnessEmpty = setupHandlerHarness([stale]);
    const handleEmpty = harnessEmpty.createListenerHandler();
    handleEmpty({});
    expect(harnessEmpty.getStored()).toEqual([]);
    expect(harnessEmpty.alerts).toEqual([]);

    const harnessEmptyFloor = setupHandlerHarness([stale]);
    const handleEmptyFloor = harnessEmptyFloor.createListenerHandler();
    handleEmptyFloor({ "Floor 1": {} });
    expect(harnessEmptyFloor.getStored()).toEqual([]);
    expect(harnessEmptyFloor.alerts).toEqual([]);
  });

  it("b. empty first snapshot does not establish baseline, so first usable snapshot does not replay existing requests", () => {
    const harness = setupHandlerHarness([makeRequest({ id: "STALE-1" })]);
    const handle = harness.createListenerHandler();

    handle(null);
    expect(harness.getStored()).toEqual([]);
    expect(harness.alerts).toEqual([]);

    handle({});
    expect(harness.getStored()).toEqual([]);
    expect(harness.alerts).toEqual([]);

    handle(floorMap([{ room: "room101" }]));
    expect(harness.getStored()).toHaveLength(1);
    expect(harness.getStored()[0]?.id).toBe("RR-1-101");
    expect(harness.alerts).toEqual([]);

    handle(floorMap([{ room: "room101" }, { room: "room102", request: "Checkout & Cart Assistance" }]));
    expect(harness.alerts).toHaveLength(1);
    expect(harness.alerts[0]?.id).toBe("RR-1-102");
  });

  it("c & e. first usable populated snapshot establishes baseline and unchanged repeated snapshots dispatch no alerts", () => {
    const populated = floorMap([{ room: "room101" }]);

    const harness = setupHandlerHarness([]);
    const primaryHandle = harness.createListenerHandler();
    const compactHandle = harness.createListenerHandler();

    primaryHandle(populated);
    compactHandle(populated);
    expect(harness.getStored()).toHaveLength(1);
    expect(harness.alerts).toEqual([]);

    primaryHandle(populated);
    compactHandle(populated);
    primaryHandle(populated);
    expect(harness.alerts).toEqual([]);
  });

  it("d. later snapshot dispatches a newly created or meaningfully updated pending request once and respects mute window", () => {
    const clearingRooms = new Map<string, number>();
    const harness = setupHandlerHarness([], clearingRooms);
    const handle = harness.createListenerHandler();

    handle(floorMap([{ room: "room101" }]));
    expect(harness.alerts).toEqual([]);

    handle(floorMap([{ room: "room101", minibar: "yes" }]));
    expect(harness.alerts).toHaveLength(1);
    expect(harness.alerts[0]?.id).toBe("RR-1-101");
    expect(harness.alerts[0]?.miniBar).toBe("yes");

    clearingRooms.set("floor1-room102", 1_008_000);
    handle(floorMap([{ room: "room101", minibar: "yes" }, { room: "room102", request: "Checkout & Cart Assistance" }]));
    expect(harness.alerts).toHaveLength(1);

    harness.setTime(1_010_000);
    handle(floorMap([
      { room: "room101", minibar: "yes" },
      { room: "room102", request: "Checkout & Cart Assistance" },
      { room: "room103" },
    ]));
    expect(harness.alerts).toHaveLength(2);
    expect(harness.alerts[1]?.id).toBe("RR-1-103");
  });

  it("f. completed, cancelled, and reopened requests follow existing semantics", () => {
    const harness = setupHandlerHarness([]);
    const handle = harness.createListenerHandler();

    handle(floorMap([{ room: "room101" }]));
    expect(harness.alerts).toEqual([]);

    handle(floorMap([{ room: "room101", request: "null" }]));
    expect(harness.getStored()[0]?.status).toBe("Completed");
    expect(harness.alerts).toEqual([]);

    handle(floorMap([{ room: "room101" }]));
    expect(harness.getStored()[0]?.status).toBe("Pending");
    expect(harness.alerts).toHaveLength(1);

    const cancelledState = harness.getStored().map((r) => ({ ...r, status: "Cancelled" as const }));
    const cancelledHarness = setupHandlerHarness(cancelledState);
    const cancelledHandle = cancelledHarness.createListenerHandler();

    cancelledHandle(floorMap([{ room: "room101" }]));
    expect(cancelledHarness.getStored()[0]?.status).toBe("Cancelled");
    expect(cancelledHarness.alerts).toEqual([]);

    cancelledHandle(floorMap([{ room: "room101" }]));
    expect(cancelledHarness.getStored()[0]?.status).toBe("Cancelled");
    expect(cancelledHarness.alerts).toEqual([]);

    cancelledHandle(floorMap([{ room: "room101", request: "Checkout & Cart Assistance" }]));
    expect(cancelledHarness.getStored()[0]?.status).toBe("Pending");
    expect(cancelledHarness.alerts).toHaveLength(1);
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// Two-alias coordinator: alias race & isolation cases
// ─────────────────────────────────────────────────────────────────────────────

describe("Issue #11 — Firebase alias coordinator race & isolation", () => {
  it("1. one alias empty while the other contains requests: requests remain", () => {
    const { handlers, getStored, alerts } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    // Primary delivers populated snapshot; compact delivers empty
    primary(floorMap([{ room: "room101" }]));
    compact(null);

    // requests from primary must still be visible
    expect(getStored().length).toBeGreaterThan(0);
    expect(getStored()[0]?.id).toBe("RR-1-101");
    expect(alerts).toEqual([]);
  });

  it("counts a null alias snapshot toward baseline readiness", () => {
    const { handlers, alerts } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    primary(floorMap([{ room: "room101" }]));
    compact(null);
    expect(alerts).toEqual([]);

    primary(floorMap([{ room: "room101", minibar: "yes" }]));
    expect(alerts).toHaveLength(1);
    expect(alerts[0]?.id).toBe("RR-1-101");
    expect(alerts[0]?.miniBar).toBe("yes");
  });

  it("2a. aliases deliver populated snapshots in order primary then compact: no startup alerts", () => {
    const { handlers, alerts } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    primary(floorMap([{ room: "room101" }]));
    compact(floorMap([{ room: "room201", floor: 2 }]));

    expect(alerts).toEqual([]);
  });

  it("2b. aliases deliver populated snapshots in order compact then primary: no startup alerts", () => {
    const { handlers, alerts, getStored } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    compact(floorMap([{ room: "room201", floor: 2 }]));
    primary(floorMap([{ room: "room101" }]));

    expect(alerts).toEqual([]);
    expect(getStored().some((r) => r.id === "RR-1-101")).toBe(true);
    expect(getStored().some((r) => r.id === "RR-2-201")).toBe(true);
  });

  it("3. both aliases empty after initialization: stale requests clear", () => {
    const { handlers, getStored, alerts } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    // Establish baseline
    primary(floorMap([{ room: "room101" }]));
    compact(floorMap([{ room: "room201", floor: 2 }]));

    expect(getStored().length).toBe(2);
    expect(alerts).toEqual([]);

    // Both aliases go empty
    primary(null);
    compact(null);

    expect(getStored()).toEqual([]);
    expect(alerts).toEqual([]);
  });

  it("4a. a later request added through primary alias triggers one alert", () => {
    const { handlers, alerts } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    primary(floorMap([{ room: "room101" }]));
    compact(floorMap([{ room: "room201", floor: 2 }]));
    expect(alerts).toEqual([]);

    primary(floorMap([{ room: "room101" }, { room: "room102", request: "Checkout & Cart Assistance" }]));
    expect(alerts).toHaveLength(1);
    expect(alerts[0]?.id).toBe("RR-1-102");
  });

  it("4b. a later request added through compact alias triggers one alert", () => {
    const { handlers, alerts } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    primary(floorMap([{ room: "room101" }]));
    compact(floorMap([{ room: "room201", floor: 2 }]));
    expect(alerts).toEqual([]);

    compact(floorMap([{ room: "room201", floor: 2 }, { room: "room202", floor: 2, request: "Checkout & Cart Assistance" }]));
    expect(alerts).toHaveLength(1);
    expect(alerts[0]?.id).toBe("RR-2-202");
  });

  it("5. duplicate request IDs across aliases do not cause duplicate alerts", () => {
    const { handlers, alerts } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    // Both aliases contain the same room
    const snap = floorMap([{ room: "room101" }]);
    primary(snap);
    compact(snap);
    expect(alerts).toEqual([]);

    // Both aliases report an update for the same room
    const updatedSnap = floorMap([{ room: "room101", minibar: "yes" }]);
    primary(updatedSnap);
    compact(updatedSnap);

    // Exactly one alert for the update (deduplicated by ID via mergeAliasRequests)
    expect(alerts).toHaveLength(1);
    expect(alerts[0]?.id).toBe("RR-1-101");
  });

  it("6. teardown resets coordinator state so a new coordinator instance starts fresh", () => {
    // First coordinator instance
    const harness1 = setupAliasHarness(2);
    const [p1, c1] = harness1.handlers as [(d: unknown) => void, (d: unknown) => void];
    p1(floorMap([{ room: "room101" }]));
    c1(floorMap([{ room: "room201", floor: 2 }]));
    expect(harness1.alerts).toEqual([]);

    // Simulate teardown: a new coordinator is created with fresh state
    const harness2 = setupAliasHarness(2);
    const [p2, c2] = harness2.handlers as [(d: unknown) => void, (d: unknown) => void];

    // New coordinator has no prior state — first snapshots are baseline again
    p2(floorMap([{ room: "room101" }]));
    c2(floorMap([{ room: "room201", floor: 2 }]));
    expect(harness2.alerts).toEqual([]);

    // New request after baseline in new coordinator alerts
    p2(floorMap([{ room: "room101" }, { room: "room102", request: "Checkout & Cart Assistance" }]));
    expect(harness2.alerts).toHaveLength(1);
    expect(harness2.alerts[0]?.id).toBe("RR-1-102");
  });

  it("baseline waits for all aliases before alerting — single missing alias suspends alerts", () => {
    const { handlers, alerts, getStored } = setupAliasHarness(2);
    const [primary, compact] = handlers as [(d: unknown) => void, (d: unknown) => void];

    // Only primary has delivered so far
    primary(floorMap([{ room: "room101" }]));
    expect(getStored().length).toBeGreaterThan(0);
    expect(alerts).toEqual([]);

    // A second snapshot on primary before compact delivers — still no alert
    primary(floorMap([{ room: "room101" }, { room: "room102", request: "Checkout & Cart Assistance" }]));
    expect(alerts).toEqual([]);

    // Now compact delivers its first usable snapshot — baseline established, still no startup alert
    compact(floorMap([{ room: "room201", floor: 2 }]));
    expect(alerts).toEqual([]);

    // A subsequent update now triggers an alert normally
    primary(floorMap([{ room: "room101" }, { room: "room102", request: "Checkout & Cart Assistance" }, { room: "room103", request: "Checkout Only" }]));
    expect(alerts).toHaveLength(1);
    expect(alerts[0]?.id).toBe("RR-1-103");
  });
});

// ─────────────────────────────────────────────────────────────────────────────
// Integration wiring structural checks
// ─────────────────────────────────────────────────────────────────────────────

describe("Issue #11 — Integration wiring in AuthContext and HotelOpsWorkspace", () => {
  it("HotelOpsWorkspace uses the single packcheck:firebase_notification event path without duplicate requests effect", () => {
    const workspace = read(src("components", "HotelOpsWorkspace.tsx"));
    expect(workspace).toMatch(/window\.addEventListener\("packcheck:firebase_notification", handleFirebaseNotif\)/);
    expect(workspace).toMatch(/processReceptionNotificationEvent\(/);
    expect(workspace).toMatch(/syncAlertedRequestsCache\(/);
    expect(workspace).not.toMatch(/prevRequestsMapRef/);
    expect(workspace).not.toMatch(/isInitialRequestsRef/);

    const guestOrderToastMatches = workspace.match(/PackCheck Guest Order Received/g) ?? [];
    expect(guestOrderToastMatches).toHaveLength(1);
  });

  it("AuthContext uses createAliasCoordinator for multi-source Firebase coordination", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/createAliasCoordinator\(/);
    expect(ctx).toMatch(/const sourceCount = usesCompact \? 2 : 1/);
    expect(ctx).toMatch(/makeFirebaseHandler\(0\)/);
    expect(ctx).toMatch(/makeFirebaseHandler\(1\)/);
    expect(ctx).not.toMatch(/initialLoadsCount/);
    expect(ctx).not.toMatch(/createHotelRequestsSnapshotHandler/);
  });
});
