import { expect, test } from "vitest";
import { isValidAccountPassword } from "../src/accountPassword";

test("checks both the minimum character count and bcrypt UTF-8 limit", () => {
  expect(isValidAccountPassword("a".repeat(11))).toBe(false);
  expect(isValidAccountPassword("界".repeat(12))).toBe(true);
  expect(isValidAccountPassword("界".repeat(24))).toBe(true);
  expect(isValidAccountPassword("界".repeat(25))).toBe(false);
  expect(isValidAccountPassword("a".repeat(12) + "\0")).toBe(false);
});
