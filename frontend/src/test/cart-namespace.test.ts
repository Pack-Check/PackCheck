import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";
import {
  extractHotelCartStatuses,
  getCartStatusPath,
  getCartStatusRootPath,
  getLegacyCartStatusPath,
  parsePositiveHotelId,
  sanitizeRtdbCartId,
} from "../lib/cartStatus";

const ROOT = path.resolve(__dirname, "../../");
const readSrc = (...parts: string[]) =>
  fs.readFileSync(path.join(ROOT, "src", ...parts), "utf-8");

describe("Issue #28 — Firebase RTDB & Frontend hotel namespacing", () => {
  it("parses only positive integer hotel IDs", () => {
    expect(parsePositiveHotelId(1)).toBe(1);
    expect(parsePositiveHotelId("42")).toBe(42);
    expect(parsePositiveHotelId(" 7 ")).toBe(7);

    expect(parsePositiveHotelId(0)).toBeUndefined();
    expect(parsePositiveHotelId(-1)).toBeUndefined();
    expect(parsePositiveHotelId(1.5)).toBeUndefined();
    expect(parsePositiveHotelId("042")).toBeUndefined();
    expect(parsePositiveHotelId("abc")).toBeUndefined();
    expect(parsePositiveHotelId("+")).toBeUndefined();
    expect(parsePositiveHotelId(null)).toBeUndefined();
    expect(parsePositiveHotelId(undefined)).toBeUndefined();
  });

  it("namespaces RTDB cartStatus root and cart paths by hotel ID", () => {
    expect(getCartStatusRootPath(1)).toBe("cartStatus/1");
    expect(getCartStatusRootPath(2)).toBe("cartStatus/2");
    expect(getCartStatusPath(1, "CRT-01")).toBe("cartStatus/1/CRT-01");
    expect(getCartStatusPath(2, "CRT-01")).toBe("cartStatus/2/CRT-01");

    // Two hotels reusing the same cart ID get distinct Firebase paths
    expect(getCartStatusPath(1, "CRT-01")).not.toBe(getCartStatusPath(2, "CRT-01"));
  });

  it("rejects missing hotel ID or unsafe Firebase path characters", () => {
    expect(getCartStatusRootPath(undefined)).toBeNull();
    expect(getCartStatusRootPath(0)).toBeNull();
    expect(getCartStatusPath(undefined, "CRT-01")).toBeNull();
    expect(getCartStatusPath(1, "")).toBeNull();
    expect(sanitizeRtdbCartId("CRT/01")).toBeNull();
    expect(sanitizeRtdbCartId("CRT.01")).toBeNull();
    expect(sanitizeRtdbCartId("CRT#01")).toBeNull();
    expect(sanitizeRtdbCartId("CRT$01")).toBeNull();
    expect(sanitizeRtdbCartId("CRT[01]")).toBeNull();
    expect(getLegacyCartStatusPath("CRT/01")).toBeNull();
  });

  it("extracts statuses only for registered carts and skips mismatched hotelId entries", () => {
    const snapshot = {
      "CRT-01": { hotelId: 1, cartId: "CRT-01", taskStatus: "IDLE", floor: 2 },
      "CRT-02": { hotelId: 2, cartId: "CRT-02", taskStatus: "IN_PROGRESS", floor: 4 },
      "UNREGISTERED": { hotelId: 1, cartId: "UNREGISTERED", taskStatus: "IDLE", floor: 1 },
    };
    const registered = [{ cartId: "CRT-01" }, { cartId: "CRT-02" }];

    const { liveStatusByCart, idleCartNorms } = extractHotelCartStatuses(
      snapshot,
      registered,
      1
    );

    expect(liveStatusByCart.has("CRT-01")).toBe(true);
    expect(liveStatusByCart.has("CRT-02")).toBe(false);
    expect(liveStatusByCart.has("UNREGISTERED")).toBe(false);
    expect(idleCartNorms.has("CRT-01")).toBe(true);
  });

  it("AuthContext and LoginForm wire hotelId for hotel-scoped Firebase subscriptions", () => {
    const authContext = readSrc("context", "AuthContext.tsx");
    const loginForm = readSrc("components", "LoginForm.tsx");

    expect(authContext).toMatch(/getCartStatusRootPath\(effectiveHotelId\)/);
    expect(authContext).toMatch(/resolveCartStatusPath\(/);
    expect(authContext).toMatch(/\/packcheck\/configuration\/current/);
    expect(authContext).toMatch(/NEXT_PUBLIC_LEGACY_CART_STATUS_FALLBACK/);
    expect(loginForm).toMatch(/pack_check_hotel_id/);
    expect(loginForm).toMatch(/data\.hotelId/);
  });
});
