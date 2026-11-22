import { expect, test, vi } from "vitest";
import { executeCommentModeration, moderationAction, moderationSelectionAfterResults, moderationSummary, moderationTargets } from "../src/commentModeration.ts";

test("dispatches approval for the selected comment with its current version", async () => {
  const result = { results: [{ id: "12", outcome: "" }] };
  const operations = { moderate: vi.fn().mockResolvedValue(result), erase: vi.fn() };
  const selected = [{ id: "12", version: '["pending",0]' }];

  await expect(executeCommentModeration("approved", selected, operations)).resolves.toEqual(result);
  expect(operations.moderate).toHaveBeenCalledExactlyOnceWith("approved", [
    { id: "12", expected_version: '["pending",0]' },
  ]);
  expect(operations.erase).not.toHaveBeenCalled();
});

test("dispatches erase separately from status moderation", async () => {
  const result = { results: [] };
  const operations = { moderate: vi.fn(), erase: vi.fn().mockResolvedValue(result) };
  const selected = [{ id: "12", version: '["pending",0]' }];

  await expect(executeCommentModeration("erase", selected, operations)).resolves.toEqual(result);
  expect(operations.erase).toHaveBeenCalledExactlyOnceWith([
    { id: "12", expected_version: '["pending",0]' },
  ]);
  expect(operations.moderate).not.toHaveBeenCalled();
});

test("validates moderation actions before submitting", () => {
  expect(moderationAction("approved")).toBe("approved");
  expect(moderationAction("")).toBeUndefined();
  expect(moderationAction("allow")).toBeUndefined();
});

test("sends the selected version for optimistic concurrency", () => {
  expect(moderationTargets([{ id: "12", version: '["pending",0]' }])).toEqual(
    [{ id: "12", expected_version: '["pending",0]' }]);
});

test("reports failed rows alongside successful updates", () => {
  expect(moderationSummary([{ outcome: "" }])).toEqual({ key: "moderationOne", updated: 1, total: 1 });
  expect(moderationSummary([{ outcome: "" }, { outcome: "comment_conflict" }])).toEqual(
    { key: "moderationPartial", updated: 1, total: 2 });
});

test("keeps unrelated and retryable rows selected after partial moderation", () => {
  const success = { id: "1", version: "pending" };
  const retry = { id: "2", version: "pending" };
  const conflict = { id: "3", version: "stale" };
  const unrelated = { id: "4", version: "approved" };
  expect(moderationSelectionAfterResults([success, retry, conflict, unrelated], [success, retry, conflict], [
    { id: "1" }, { id: "2", retryable: true }, { id: "3", retryable: false },
  ])).toEqual([retry, unrelated]);
});

test("does not restore a selection that disappeared while moderation was running", () => {
  const row = { id: "2", version: "pending" };
  expect(moderationSelectionAfterResults([], [row], [{ id: "2", retryable: true }])).toEqual([]);
});
