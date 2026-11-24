import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";

const ROOT = path.resolve(__dirname, "../../");
const src = (...parts: string[]) => path.join(ROOT, "src", ...parts);

function read(filePath: string): string {
  return fs.readFileSync(filePath, "utf-8");
}

const workspace = read(src("components", "HotelOpsWorkspace.tsx"));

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
    // The fallback ternary that used to substitute hard-coded carts is gone.
    expect(workspace).toMatch(/const availableCartsList = useMemo\(\(\) => \{/);
    expect(workspace).toMatch(/const list = carts \?\? \[\]/);
    expect(workspace).not.toMatch(/carts && carts\.length > 0 \? carts : \[/);
  });

  it("handleOpenAssignCart builds choices only from registered carts", () => {
    expect(workspace).toMatch(/const handleOpenAssignCart = \(req: OperationalRequest\) => \{/);
    expect(workspace).toMatch(/const list = carts \?\? \[\]/);
  });

  it("shows an explanation when no carts are registered", () => {
    expect(workspace).toMatch(/No carts registered for this hotel/);
    expect(workspace).toMatch(/Register a cart in Fleet Operations before dispatching/);
  });

  it("disables cart selection and dispatch when no carts are available", () => {
    // The empty-state branch replaces the form entirely, so no select or
    // submit button is rendered when there are no carts.
    expect(workspace).toMatch(/availableCartsList\.length === 0 \? \(/);
    expect(workspace).toMatch(/<form onSubmit=\{handleConfirmAssignCart\}/);
  });

  it("backend TaskService rejects carts not belonging to the hotel", () => {
    const taskService = read(
      path.join(ROOT, "..", "backend", "src", "main", "java", "com", "hotel", "packcheck", "service", "TaskService.java")
    );
    expect(taskService).toMatch(/findByCartIdAndHotelHotelId/);
    expect(taskService).toMatch(/orElseThrow/);
    expect(taskService).toMatch(/Cart not found for this hotel\./);
  });
});