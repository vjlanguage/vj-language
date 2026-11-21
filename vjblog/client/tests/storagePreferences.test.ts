import { expect, test } from "vitest";
import { defaultAfterOssChange, hasEnabledDefault } from "../src/storagePreferences";

test("changes the default only when the newly selected provider can be used", () => {
  expect(defaultAfterOssChange(true, true, true, "local")).toBe("oss");
  expect(defaultAfterOssChange(true, false, true, "local")).toBe("local");
  expect(defaultAfterOssChange(false, true, true, "oss")).toBe("local");
  expect(defaultAfterOssChange(false, true, false, "oss")).toBe("oss");
});

test("rejects saving a disabled or absent default provider", () => {
  const local = { id: "local" } as const;
  const oss = { id: "oss" } as const;
  expect(hasEnabledDefault([local, oss], { local: true, oss: false }, "local")).toBe(true);
  expect(hasEnabledDefault([local, oss], { local: true, oss: false }, "oss")).toBe(false);
  expect(hasEnabledDefault([local], { local: true, oss: true }, "oss")).toBe(false);
});
