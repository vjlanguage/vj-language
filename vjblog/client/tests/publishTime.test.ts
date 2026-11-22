import { expect, test } from "vitest";
import { localPublishTime, sqlitePublishTime } from "../src/publishTime";

test("round-trips a stored UTC timestamp through the browser date input", () => {
  const stored = "2026-11-21 12:34:56";
  expect(sqlitePublishTime(localPublishTime(stored))).toBe(stored);
  expect(localPublishTime("2026-11-21T12:34:56Z")).toBe(localPublishTime(stored));
});

test("treats a date input as local wall time while storing UTC", () => {
  const local = "2026-11-22T02:34:56";
  const date = new Date(2026, 10, 22, 2, 34, 56);
  expect(sqlitePublishTime(local)).toBe(date.toISOString().slice(0, 19).replace("T", " "));
  expect(localPublishTime("")).toBe("");
  expect(localPublishTime("invalid")).toBe("");
});
