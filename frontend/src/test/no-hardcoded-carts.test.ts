import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";

const ROOT = path.resolve(__dirname, "../../");
const src = (...parts: string[]) => path.join(ROOT, "src", ...parts);

function read(filePath: string): string {
  return fs.readFileSync(filePath, "utf-8");
}

const workspace = read(src("components", "HotelOpsWorkspace.tsx"));
const authContext = read(src("context", "AuthContext.tsx"));

describe("Assign Cart — no hard-coded fallback", () => {
  it("does not contain hard-coded CRT-01/CRT-02/CRT-03 cart fallback", () => {
    expect(workspace).not.toMatch(/id:\s*["']CRT-01["']/);
    expect(workspace).not.toMatch(/id:\s*["']CRT-02["']/);
    expect(workspace).not.toMatch(/id:\s*["']CRT-03["']/);
    expect(workspace).not.toMatch(/Service Cart 01/);
    expect(workspace).not.toMatch(/Service Cart 02/);
    expect(workspace).not.toMatch(/Service Cart 03/);
  });

  it("availableCartsList is built only from the hotel's registered carts", () => {
    expect(workspace).toMatch(/const availableCartsList = useMemo\(\(\) => \{/);
    expect(workspace).toMatch(/const list = carts \?\? \[\]/);
    expect(workspace).not.toMatch(/carts && carts\.length > 0 \? carts : \[/);
  });

  it("handleOpenAssignCart builds choices only from registered carts", () => {
    expect(workspace).toMatch(/const handleOpenAssignCart = \(req: OperationalRequest\) => \{/);
    expect(workspace).toMatch(/const list = carts \?\? \[\]/);
  });

  it("shows no-fleet message when no carts are registered", () => {
    expect(workspace).toMatch(/No carts registered for this hotel/);
    expect(workspace).toMatch(/Register a cart in Fleet Operations before dispatching/);
  });

  it("shows no-available-carts message when carts exist but none are available", () => {
    expect(workspace).toMatch(/No carts available for dispatch/);
    expect(workspace).toMatch(/All registered carts are currently occupied, in maintenance, or already assigned/);
  });

  it("no-fleet and no-available-cart messages are distinct", () => {
    const noFleetMsg = "No carts registered for this hotel";
    const noAvailableMsg = "No carts available for dispatch";
    expect(workspace).toMatch(noFleetMsg);
    expect(workspace).toMatch(noAvailableMsg);
    expect(noFleetMsg).not.toBe(noAvailableMsg);
  });

  it("renders the assign-cart form only when registered carts exist and at least one is available", () => {
    expect(workspace).toMatch(/carts\.length === 0 \? \(/);
    expect(workspace).toMatch(/availableCartsList\.length === 0 \? \(/);
    expect(workspace).toMatch(/<form onSubmit=\{handleConfirmAssignCart\}/);
  });

  it("keeps cart selection and dispatch controls hidden in both empty states", () => {
    // The form is rendered only after both empty-state branches, so when either
    // branch is taken the select and submit button are not rendered.
    const formSection = workspace.slice(
      workspace.indexOf("{carts.length === 0 ? ("),
      workspace.indexOf("<form onSubmit={handleConfirmAssignCart}") + "<form onSubmit={handleConfirmAssignCart}>".length
    );
    // The form opening tag must appear after both conditional branches
    expect(formSection).toMatch(/<form onSubmit=\{handleConfirmAssignCart\}/);
  });

  it("backend TaskService rejects carts not belonging to the hotel", () => {
    const taskService = read(
      path.join(ROOT, "..", "backend", "src", "main", "java", "com", "hotel", "packcheck", "service", "TaskService.java")
    );
    expect(taskService).toMatch(/findByCanonicalCartIdAndHotelHotelId/);
    expect(taskService).toMatch(/orElseThrow/);
    expect(taskService).toMatch(/Cart not found for this hotel\./);
  });

  it("Firebase cart discovery admits only hotel-scoped backend-registered carts", () => {
    expect(authContext).toMatch(/let registeredCarts:/);
    expect(authContext).toMatch(/if \(!registeredIds\.has\(norm\)\) return;/);
    expect(authContext).toMatch(/let latestCartStatusSnapshot: Record<string, unknown> = \{\}/);
    expect(authContext).toMatch(/latestCartStatusSnapshot = isRecord\(data\) \? data : \{\};\s*refreshLiveCartStatuses\(\)/);
    expect(authContext).toMatch(/registeredCartsLoaded = true;\s*refreshLiveCartStatuses\(\)/);
    expect(authContext).toMatch(/const abortController = new AbortController\(\)/);
    expect(authContext).toMatch(/signal: abortController\.signal/);
    expect(authContext).toMatch(/activeSession = false/);
    expect(authContext).toMatch(/const normalizeCartId = \(value\?: string\) =>\s*\(value \|\| ""\)\.trim\(\)\.toUpperCase\(\)/);
    expect(authContext).toMatch(/getCartStatusRootPath\(/);
    expect(authContext).not.toMatch(/updated\.push\(\{\s*id: cartId/);
  });

  it("Firebase matching preserves punctuation-distinct cart IDs", () => {
    const normalizeCartId = authContext.match(
      /const normalizeCartId = \(value\?: string\) =>\s*([^\n]+)/
    )?.[1];
    expect(normalizeCartId?.trim()).toBe('(value || "").trim().toUpperCase();');
    expect(normalizeCartId).not.toContain("replace(");
    expect(authContext).not.toMatch(/replace\(\/\[\^a-zA-Z0-9\]\/g, ""\)\.toLowerCase\(\)/);
    expect(workspace).not.toMatch(/replace\(\/\[\^a-zA-Z0-9\]\/g, ""\)\.toLowerCase\(\)/);
  });

  it("cart registration scopes uniqueness by (hotel_id, canonical_cart_id) rather than global cart ID", () => {
    const cartEntity = read(
      path.join(ROOT, "..", "backend", "src", "main", "java", "com", "hotel", "packcheck", "entity", "Cart.java")
    );
    const cartRepository = read(
      path.join(ROOT, "..", "backend", "src", "main", "java", "com", "hotel", "packcheck", "repository", "CartRepository.java")
    );
    const cartService = read(
      path.join(ROOT, "..", "backend", "src", "main", "java", "com", "hotel", "packcheck", "service", "CartService.java")
    );

    expect(cartEntity).toMatch(/name = "uk_cart_hotel"/);
    expect(cartEntity).toMatch(/columnNames = \{"hotel_id", "canonical_cart_id"\}/);
    expect(cartEntity).not.toMatch(/name = "uk_canonical_cart_id"/);
    expect(cartRepository).toMatch(/existsByCanonicalCartIdAndHotelHotelId/);
    expect(cartRepository).toMatch(/findByCanonicalCartIdAndHotelHotelId/);
    expect(cartRepository).not.toMatch(/existsByCanonicalCartId\(/);
    expect(cartRepository).not.toMatch(/findByCanonicalCartId\(/);
    expect(cartService).toMatch(/existsByCanonicalCartIdAndHotelHotelId/);
  });
});
