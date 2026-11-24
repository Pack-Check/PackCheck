import { describe, it, expect } from "vitest";
import fs from "fs";
import path from "path";

const workspace = fs.readFileSync(
  path.resolve(__dirname, "../components/HotelOpsWorkspace.tsx"),
  "utf-8"
);

describe("Overview cart count refresh", () => {
  it("refetches API counts when the carts array changes", () => {
    expect(workspace).toMatch(/fetchCounts\(\);\s*},\s*\[carts\]\);/);
  });
});
