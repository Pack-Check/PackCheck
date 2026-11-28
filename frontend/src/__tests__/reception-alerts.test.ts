import { describe, it, expect, vi } from "vitest";
import fs from "fs";
import path from "path";
import type { OperationalRequest } from "../lib/mockDb";
import {
  findChangedPendingGuestRequests,
  getRoomMuteKey,
  hasRequestAlertChanged,
  isAlertablePendingRequest,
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

describe("Issue #11 — Reception alert deduplication logic", () => {
  it("accepts only active non-empty Pending guest requests", () => {
    expect(isAlertablePendingRequest(makeRequest())).toBe(true);
    expect(isAlertablePendingRequest(makeRequest({ status: "Completed" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ status: "Cancelled" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ title: "" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ title: "No Active Request" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ requestType: "No Active Request" }))).toBe(false);
    expect(isAlertablePendingRequest(makeRequest({ title: "No active order" }))).toBe(false);
  });

  it("alerts once for a new pending request and ignores already-seen unchanged requests", () => {
    const req = makeRequest();
    expect(hasRequestAlertChanged(req, undefined)).toBe(true);
    expect(hasRequestAlertChanged({ ...req }, req)).toBe(false);
  });

  it("alerts when a pending guest request title changes or minibar turns on", () => {
    const initial = makeRequest({ title: "Checkout Only", miniBar: "no" });
    const updatedTitle = makeRequest({ title: "Checkout & Cart Assistance", miniBar: "no" });
    const miniBarOn = makeRequest({ title: "Checkout & Cart Assistance", miniBar: "yes" });
    const miniBarOff = makeRequest({ title: "Checkout & Cart Assistance", miniBar: "no" });

    expect(hasRequestAlertChanged(updatedTitle, initial)).toBe(true);
    expect(hasRequestAlertChanged(miniBarOn, updatedTitle)).toBe(true);
    expect(hasRequestAlertChanged(miniBarOff, miniBarOn)).toBe(false);
  });

  it("alerts when a previously completed request is re-opened as Pending", () => {
    const completed = makeRequest({ status: "Completed", title: "No Active Request" });
    const reopened = makeRequest({ status: "Pending", title: "Checkout Only" });

    expect(hasRequestAlertChanged(reopened, completed)).toBe(true);
  });

  it("respects room mute windows when filtering changed pending guest requests", () => {
    const req = makeRequest({ reqFloor: 2, floor: 2, reqRoom: "room204" });
    const muteKey = getRoomMuteKey(req);
    const now = 1_000_000;
    const clearingRooms = new Map<string, number>([[muteKey, now + 5_000]]);

    expect(findChangedPendingGuestRequests([req], [], clearingRooms, now)).toEqual([]);
    expect(findChangedPendingGuestRequests([req], [], clearingRooms, now + 6_000)).toEqual([req]);
  });

  it("triggers exactly one chime, toast, and popup per new or updated guest request across repeated events", () => {
    const playChime = vi.fn();
    const showToast = vi.fn();
    const setPopup = vi.fn();
    const alerted = new Map<string, OperationalRequest>();

    const handleNotificationEvent = (req: OperationalRequest) => {
      const prev = alerted.get(req.id);
      if (!hasRequestAlertChanged(req, prev)) return;
      alerted.set(req.id, req);
      playChime();
      setPopup(req);
      showToast(req.id);
    };

    const syncRequestsState = (requests: OperationalRequest[]) => {
      const byId = new Map(requests.map((r) => [r.id, r]));
      for (const [id, prevAlerted] of alerted.entries()) {
        const current = byId.get(id);
        if (!current || current.status !== "Pending") {
          alerted.delete(id);
        } else if (prevAlerted.miniBar === "yes" && current.miniBar !== "yes") {
          alerted.set(id, current);
        }
      }
    };

    const created = makeRequest({ id: "RR-1-105", reqRoom: "room105", title: "Checkout Only" });
    // Dispatch event + sync requests state (simulating AuthContext updating both)
    handleNotificationEvent(created);
    syncRequestsState([created]);
    // Duplicate event with identical state should be ignored without resetting popup
    handleNotificationEvent({ ...created });

    expect(playChime).toHaveBeenCalledTimes(1);
    expect(showToast).toHaveBeenCalledTimes(1);
    expect(setPopup).toHaveBeenCalledTimes(1);

    // Genuine update (minibar turned on) triggers exactly one new alert
    const updated = makeRequest({ id: "RR-1-105", reqRoom: "room105", title: "Checkout Only", miniBar: "yes" });
    handleNotificationEvent(updated);
    syncRequestsState([updated]);
    handleNotificationEvent({ ...updated });

    expect(playChime).toHaveBeenCalledTimes(2);
    expect(showToast).toHaveBeenCalledTimes(2);
    expect(setPopup).toHaveBeenCalledTimes(2);

    // Completing and re-opening triggers one alert on re-open
    const completed = makeRequest({ id: "RR-1-105", reqRoom: "room105", status: "Completed", title: "No Active Request" });
    syncRequestsState([completed]);
    handleNotificationEvent(completed);
    const reopened = makeRequest({ id: "RR-1-105", reqRoom: "room105", status: "Pending", title: "Checkout Only" });
    handleNotificationEvent(reopened);

    expect(playChime).toHaveBeenCalledTimes(3);
    expect(showToast).toHaveBeenCalledTimes(3);
    expect(setPopup).toHaveBeenCalledTimes(3);
  });
});

describe("Issue #11 — Single alert path in AuthContext and HotelOpsWorkspace", () => {
  it("HotelOpsWorkspace removes the duplicate requests-state alert effect", () => {
    const workspace = read(src("components", "HotelOpsWorkspace.tsx"));
    expect(workspace).toMatch(/window\.addEventListener\("packcheck:firebase_notification", handleFirebaseNotif\)/);
    expect(workspace).not.toMatch(/prevRequestsMapRef/);
    expect(workspace).not.toMatch(/isInitialRequestsRef/);
    expect(workspace).toMatch(/hasRequestAlertChanged\(req, prevAlerted\)/);

    // Only one listener handles "🛎️ PackCheck Guest Order Received"
    const guestOrderToastMatches = workspace.match(/PackCheck Guest Order Received/g) ?? [];
    expect(guestOrderToastMatches).toHaveLength(1);
  });

  it("AuthContext tracks initial load per Firebase listener and uses findChangedPendingGuestRequests", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const createSnapshotHandler = \(\) => \{/);
    expect(ctx).toMatch(/let hasLoadedInitial = false;/);
    expect(ctx).toMatch(/findChangedPendingGuestRequests\(/);
    expect(ctx).not.toMatch(/initialLoadsCount/);
  });
});
