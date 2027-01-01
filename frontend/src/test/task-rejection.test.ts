import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";
import { extractHotelCartStatuses, extractTaskErrorMessage } from "../lib/cartStatus";

const ROOT = path.resolve(__dirname, "../../");
const readSrc = (...parts: string[]) =>
  fs.readFileSync(path.join(ROOT, "src", ...parts), "utf-8");

describe("Issue #29 — Task rejection error extraction and RTDB refusal tracking", () => {
  it("extracts plain-text HTTP 409 conflict reasons returned by TaskController", async () => {
    const response = {
      status: 409,
      text: async () => "Cart CRT-10 rejected the task because it is busy.",
    };

    await expect(extractTaskErrorMessage(response)).resolves.toBe(
      "Cart CRT-10 rejected the task because it is busy."
    );
  });

  it("extracts JSON message/error fields and provides a sensible 409 fallback on empty body", async () => {
    await expect(
      extractTaskErrorMessage({
        status: 409,
        text: async () => JSON.stringify({ message: "Cart CRT-10 is in maintenance mode." }),
      })
    ).resolves.toBe("Cart CRT-10 is in maintenance mode.");

    await expect(
      extractTaskErrorMessage({
        status: 409,
        text: async () => "",
      })
    ).resolves.toBe("Cart rejected the task request because it is busy or unavailable.");
  });

  it("does not treat an IDLE status carrying a refusal reason as task completion", () => {
    const snapshot = {
      "CRT-10": {
        hotelId: 1,
        cartId: "CRT-10",
        taskId: "task-123",
        taskStatus: "IDLE",
        refused: "MAINTENANCE",
      },
      "CRT-11": {
        hotelId: 1,
        cartId: "CRT-11",
        taskStatus: "IDLE",
      },
    };
    const registered = [{ cartId: "CRT-10" }, { cartId: "CRT-11" }];

    const { liveStatusByCart, idleCartNorms } = extractHotelCartStatuses(
      snapshot,
      registered,
      1
    );

    expect(liveStatusByCart.get("CRT-10")?.refused).toBe("MAINTENANCE");
    expect(idleCartNorms.has("CRT-10")).toBe(false);
    expect(idleCartNorms.has("CRT-11")).toBe(true);
  });

  it("HotelOpsWorkspace surfaces HTTP 409 rejection messages via extractTaskErrorMessage", () => {
    const workspace = readSrc("components", "HotelOpsWorkspace.tsx");
    expect(workspace).toMatch(/extractTaskErrorMessage\(response\)/);
    expect(workspace).toMatch(/response\.status === 409 \? ["']Cart Unavailable["'] : ["']Request Failed["']/);
    expect(workspace).toMatch(/WAITING_FOR_ACCEPT/);
  });
});
