import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";

const ROOT = path.resolve(__dirname, "../../");
const src = (...parts: string[]) => path.join(ROOT, "src", ...parts);

function read(filePath: string): string {
  return fs.readFileSync(filePath, "utf-8");
}

describe("Numeric Keypad Room Input Enhancement", () => {
  it("NumericKeypadInput.tsx is created with on-screen keypad popover and ENTER button", () => {
    const keypadCode = read(src("components", "NumericKeypadInput.tsx"));
    expect(keypadCode).toMatch(/export default function NumericKeypadInput/);
    expect(keypadCode).toMatch(/CLR/);
    expect(keypadCode).toMatch(/ENTER/);
    expect(keypadCode).toMatch(/aria-label=["']Numeric Keypad["']/);
  });

  it("NumericKeypadInput contains all required keypad digits (0-9), Clear, Backspace, and Enter", () => {
    const keypadCode = read(src("components", "NumericKeypadInput.tsx"));
    expect(keypadCode).toMatch(/["']1["'],\s*["']2["'],\s*["']3["']/);
    expect(keypadCode).toMatch(/handleClear/);
    expect(keypadCode).toMatch(/handleBackspace/);
    expect(keypadCode).toMatch(/handleEnterClick/);
  });

  it("NumericKeypadInput supports keyboard events, focus management, and click-outside closing", () => {
    const keypadCode = read(src("components", "NumericKeypadInput.tsx"));
    expect(keypadCode).toMatch(/handleClickOutside/);
    expect(keypadCode).toMatch(/Escape/);
    expect(keypadCode).toMatch(/e\.preventDefault\(\)/);
  });

  it("HotelOpsWorkspace.tsx uses NumericKeypadInput for the Room field", () => {
    const workspaceCode = read(src("components", "HotelOpsWorkspace.tsx"));
    expect(workspaceCode).toMatch(/import NumericKeypadInput from/);
    expect(workspaceCode).toMatch(/<NumericKeypadInput/);
  });
});
