import { describe, it, expect, vi } from "vitest";
import fs from "fs";
import path from "path";
import type { OperationalRequest } from "../lib/mockDb";
import type { HotelFloorsMap } from "../lib/hotelData";
import {
  createHotelRequestsSnapshotHandler,
  findChangedPendingGuestRequests,
  getRoomMuteKey,
  hasRequestAlertChanged,
  isAlertablePendingRequest,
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
    expect(showToast).toHaveBeenCalledTimes(1);
    expect(setPopup).toHaveBeenCalledTimes(1);

    const updated = makeRequest({ id: "RR-1-105", reqRoom: "room105", title: "Checkout Only", miniBar: "yes" });
    expect(trigger(updated)).toBe(true);
    syncAlertedRequestsCache([updated], alerted);
    expect(trigger({ ...updated })).toBe(false);

    expect(playChime).toHaveBeenCalledTimes(2);
    expect(showToast).toHaveBeenCalledTimes(2);
    expect(setPopup).toHaveBeenCalledTimes(2);

    // Completing and re-opening triggers one alert on re-open
    const completed = makeRequest({ id: "RR-1-105", reqRoom: "room105", status: "Completed", title: "No Active Request" });
    syncAlertedRequestsCache([completed], alerted);
    expect(trigger(completed)).toBe(false);

    const reopened = makeRequest({ id: "RR-1-105", reqRoom: "room105", status: "Pending", title: "Checkout Only" });
    expect(trigger(reopened)).toBe(true);

    expect(playChime).toHaveBeenCalledTimes(3);
    expect(showToast).toHaveBeenCalledTimes(3);
    expect(setPopup).toHaveBeenCalledTimes(3);
  });
});

describe("Issue #11 — Exported createHotelRequestsSnapshotHandler baseline & updates", () => {
  function setupHandlerHarness(initialRequests: OperationalRequest[] = [], clearingRooms?: Map<string, number>) {
    let stored = initialRequests;
    const stateHistory: OperationalRequest[][] = [];
    const alerts: OperationalRequest[] = [];
    let currentTime = 1_000_000;

    const createListenerHandler = () =>
      createHotelRequestsSnapshotHandler({
        getPrevRequests: () => stored,
        saveRequests: (next) => {
          stored = next;
        },
        setRequestsState: (next) => {
          stateHistory.push(next);
        },
        clearingRooms,
        onAlert: (req) => {
          alerts.push(req);
        },
        now: () => currentTime,
      });

    return {
      createListenerHandler,
      getStored: () => stored,
      stateHistory,
      alerts,
      setTime: (t: number) => {
        currentTime = t;
      },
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

    // Re-seed stale state and verify empty object / empty floor map also clears to []
    const harnessEmptyObj = setupHandlerHarness([stale]);
    const handleEmptyObj = harnessEmptyObj.createListenerHandler();
    handleEmptyObj({});
    expect(harnessEmptyObj.getStored()).toEqual([]);
    expect(harnessEmptyObj.alerts).toEqual([]);

    const harnessEmptyFloor = setupHandlerHarness([stale]);
    const handleEmptyFloor = harnessEmptyFloor.createListenerHandler();
    handleEmptyFloor({ "Floor 1": {} });
    expect(harnessEmptyFloor.getStored()).toEqual([]);
    expect(harnessEmptyFloor.alerts).toEqual([]);
  });

  it("b. empty first snapshot does not establish baseline, so first usable snapshot does not replay existing requests", () => {
    const harness = setupHandlerHarness([makeRequest({ id: "STALE-1" })]);
    const handle = harness.createListenerHandler();

    // First snapshot is empty/null: clears stale state, does NOT complete initial load
    handle(null);
    expect(harness.getStored()).toEqual([]);
    expect(harness.alerts).toEqual([]);

    handle({});
    expect(harness.getStored()).toEqual([]);
    expect(harness.alerts).toEqual([]);

    // First subsequent usable populated snapshot must establish baseline only (no alerts)
    const baselineSnapshot: HotelFloorsMap = {
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
      },
    };
    handle(baselineSnapshot);
    expect(harness.getStored()).toHaveLength(1);
    expect(harness.getStored()[0]?.id).toBe("RR-1-101");
    expect(harness.alerts).toEqual([]);

    // Next snapshot with a genuinely new request alerts once
    handle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
        room102: { Floor: 1, Request: "Checkout & Cart Assistance", MiniBar: "yes" },
      },
    });
    expect(harness.alerts).toHaveLength(1);
    expect(harness.alerts[0]?.id).toBe("RR-1-102");
  });

  it("c & e. first usable populated snapshot establishes baseline and unchanged repeated snapshots dispatch no alerts", () => {
    const populated: HotelFloorsMap = {
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
      },
    };

    const harness = setupHandlerHarness([]);
    const primaryHandle = harness.createListenerHandler();
    const compactHandle = harness.createListenerHandler();

    // Isolated primary & compact handlers both treat their first usable snapshot as baseline
    primaryHandle(populated);
    compactHandle(populated);
    expect(harness.getStored()).toHaveLength(1);
    expect(harness.alerts).toEqual([]);

    // Repeated identical snapshots dispatch no alerts
    primaryHandle(populated);
    compactHandle(populated);
    primaryHandle(populated);
    expect(harness.alerts).toEqual([]);
  });

  it("d. later snapshot dispatches a newly created or meaningfully updated pending request once and respects mute window", () => {
    const clearingRooms = new Map<string, number>();
    const harness = setupHandlerHarness([], clearingRooms);
    const handle = harness.createListenerHandler();

    // Establish baseline
    handle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
      },
    });
    expect(harness.alerts).toEqual([]);

    // Meaningful update on existing room (minibar turns on)
    handle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "yes" },
      },
    });
    expect(harness.alerts).toHaveLength(1);
    expect(harness.alerts[0]?.id).toBe("RR-1-101");
    expect(harness.alerts[0]?.miniBar).toBe("yes");

    // Muted room update is suppressed during mute window
    clearingRooms.set("floor1-room102", 1_008_000);
    handle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "yes" },
        room102: { Floor: 1, Request: "Checkout & Cart Assistance", MiniBar: "no" },
      },
    });
    expect(harness.alerts).toHaveLength(1);

    // After mute expires, a new request on room103 alerts once
    harness.setTime(1_010_000);
    handle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "yes" },
        room102: { Floor: 1, Request: "Checkout & Cart Assistance", MiniBar: "no" },
        room103: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
      },
    });
    expect(harness.alerts).toHaveLength(2);
    expect(harness.alerts[1]?.id).toBe("RR-1-103");
  });

  it("f. completed, cancelled, and reopened requests follow existing semantics", () => {
    const harness = setupHandlerHarness([]);
    const handle = harness.createListenerHandler();

    // Baseline with active pending request
    handle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
      },
    });
    expect(harness.alerts).toEqual([]);

    // Completed in Firebase (Request: null) -> clears pending status without alerting
    handle({
      "Floor 1": {
        room101: { Floor: 1, Request: null as unknown as string, MiniBar: "no" },
      },
    });
    expect(harness.getStored()[0]?.status).toBe("Completed");
    expect(harness.alerts).toEqual([]);

    // Reopened in Firebase -> alerts once
    handle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
      },
    });
    expect(harness.getStored()[0]?.status).toBe("Pending");
    expect(harness.alerts).toHaveLength(1);

    // Cancelled locally -> subsequent identical Firebase snapshot preserves Cancelled and does not alert
    const cancelledState = harness.getStored().map((r) => ({
      ...r,
      status: "Cancelled" as const,
    }));
    // Simulate local updateRequestStatus(..., "Cancelled") saving to localStorage
    const cancelledHarness = setupHandlerHarness(cancelledState);
    const cancelledHandle = cancelledHarness.createListenerHandler();
    // Baseline populated load on listener
    cancelledHandle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
      },
    });
    expect(cancelledHarness.getStored()[0]?.status).toBe("Cancelled");
    expect(cancelledHarness.alerts).toEqual([]);

    // Repeated snapshot while still Cancelled does not alert
    cancelledHandle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout Only", MiniBar: "no" },
      },
    });
    expect(cancelledHarness.getStored()[0]?.status).toBe("Cancelled");
    expect(cancelledHarness.alerts).toEqual([]);

    // Guest submits a new request title while Cancelled -> reopens and alerts once
    cancelledHandle({
      "Floor 1": {
        room101: { Floor: 1, Request: "Checkout & Cart Assistance", MiniBar: "no" },
      },
    });
    expect(cancelledHarness.getStored()[0]?.status).toBe("Pending");
    expect(cancelledHarness.alerts).toHaveLength(1);
    expect(hasRequestAlertChanged(cancelledHarness.alerts[0]!, cancelledState[0])).toBe(true);
  });
});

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

  it("AuthContext uses separate createHotelRequestsSnapshotHandler instances for primary and compact listeners", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/createHotelRequestsSnapshotHandler\(/);
    expect(ctx).toMatch(/primaryRef,\s*createSnapshotHandler\(\)/);
    expect(ctx).toMatch(/compactRef,\s*createSnapshotHandler\(\)/);
    expect(ctx).not.toMatch(/initialLoadsCount/);
  });
});
