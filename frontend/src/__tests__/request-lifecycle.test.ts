import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";
import { getNextRequestStage, getNextStageButtonLabel, RequestStage } from "../lib/mockDb";

const ROOT = path.resolve(__dirname, "../../");
const src = (...parts: string[]) => path.join(ROOT, "src", ...parts);

function read(filePath: string): string {
  return fs.readFileSync(filePath, "utf-8");
}

describe("Standardized Operational Request Lifecycle", () => {
  it("defines central RequestStage enum with all operational states", () => {
    expect(RequestStage.REQUEST).toBe("REQUEST");
    expect(RequestStage.SENT).toBe("SENT");
    expect(RequestStage.WAITING).toBe("WAITING");
    expect(RequestStage.IN_PROGRESS).toBe("IN_PROGRESS");
    expect(RequestStage.CART_REACHED_GUEST).toBe("CART_REACHED_GUEST");
    expect(RequestStage.COMPLETED).toBe("COMPLETED");
    expect(RequestStage.CANCELLED).toBe("CANCELLED");
  });

  it("getNextRequestStage follows exact transition order: SENT -> WAITING -> IN_PROGRESS -> CART_REACHED_GUEST -> COMPLETED", () => {
    expect(getNextRequestStage("Sent")).toBe("Waiting");
    expect(getNextRequestStage("Waiting")).toBe("In Progress");
    expect(getNextRequestStage("In Progress")).toBe("Cart Reached Guest");
    expect(getNextRequestStage("Cart Reached Guest")).toBe("Completed");
    expect(getNextRequestStage("Completed")).toBe("Completed");
  });

  it("getNextStageButtonLabel provides clear button text for each step", () => {
    expect(getNextStageButtonLabel("Sent")).toBe("Waiting");
    expect(getNextStageButtonLabel("Waiting")).toBe("In Progress");
    expect(getNextStageButtonLabel("In Progress")).toBe("Arrived at Guest");
    expect(getNextStageButtonLabel("Cart Reached Guest")).toBe("Complete");
  });

  it("AuthContext.tsx updateRequestStatus releases cart occupancy on request completion or cancellation", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/updateRequestStatus = \(id: string, status: "Completed" \| "Cancelled"\)/);
    expect(ctx).toMatch(/occupancy:\s*["']AVAILABLE["']/);
    expect(ctx).toMatch(/saveCarts\(updatedCarts\)/);
  });

  it("AuthContext.tsx advanceRequestForCart uses getNextRequestStage for state transitions", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/advanceRequestForCart = \(cartId: string\)/);
    expect(ctx).toMatch(/getNextRequestStage\(activeRequest\.actionState\)/);
    expect(ctx).toMatch(/occupancy:\s*nextState === ["']Completed["']/);
  });

  it("AuthContext.tsx reconciles cart occupancy on initial load and login", () => {
    const ctx = read(src("context", "AuthContext.tsx"));
    expect(ctx).toMatch(/const reconciledCarts = loadedCarts\.map/);
    expect(ctx).toMatch(/!hasPending && cart\.occupancy === ["']OCCUPIED["']/);
  });

  it("HotelOpsWorkspace.tsx calculates isAvailable using activeRequest presence and occupancy", () => {
    const workspace = read(src("components", "HotelOpsWorkspace.tsx"));
    expect(workspace).toMatch(/isAvailable = \(cart\.occupancy === ["']AVAILABLE["'] \|\| !activeRequest\) && cart\.status === ["']Active["']/);
    expect(workspace).toMatch(/getNextStageButtonLabel\(activeRequest\.actionState\)/);
  });
});
