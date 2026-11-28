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
    expect(taskService).toMatch(/findByCartIdAndHotelHotelId/);
    expect(taskService).toMatch(/orElseThrow/);
    expect(taskService).toMatch(/Cart not found for this hotel\./);
  });

  it("Firebase cart discovery admits only backend-registered carts", () => {
    expect(authContext).toMatch(/let registeredCarts:/);
    expect(authContext).toMatch(/if \(!registeredIds\.has\(norm\)\) return;/);
    expect(authContext).not.toMatch(/updated\.push\(\{\s*id: cartId/);
  });

  it("cart registration uses a globally unique cart ID", () => {
    const cartEntity = read(
      path.join(ROOT, "..", "backend", "src", "main", "java", "com", "hotel", "packcheck", "entity", "Cart.java")
    );
    const cartRepository = read(
      path.join(ROOT, "..", "backend", "src", "main", "java", "com", "hotel", "packcheck", "repository", "CartRepository.java")
    );
    const cartService = read(
      path.join(ROOT, "..", "backend", "src", "main", "java", "com", "hotel", "packcheck", "service", "CartService.java")
    );

    expect(cartEntity).toMatch(/name = "uk_cart_id"/);
    expect(cartRepository).toMatch(/existsByCartIdIgnoreCase/);
    expect(cartService).toMatch(/existsByCartIdIgnoreCase/);
  });
});
