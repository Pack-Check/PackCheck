import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";

const workspace = fs.readFileSync(
  path.resolve(__dirname, "../components/HotelOpsWorkspace.tsx"),
  "utf-8"
);

describe("Overview cart count refresh", () => {
  it("refetches API counts when cart IDs or statuses change", () => {
    expect(workspace).toMatch(/map\(\(\{ id, status \}\) => \[id, status\]\)/);
    expect(workspace).toMatch(/},\s*\[cartCountKey\]\);/);
    expect(workspace).not.toMatch(/},\s*\[carts\]\);/);
  });
});
