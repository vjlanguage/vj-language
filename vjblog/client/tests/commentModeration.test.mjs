import { expect, test } from "vitest";
import { moderationAction, moderationSummary, moderationTargets } from "../src/commentModeration.ts";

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
  expect(moderationSummary([{ outcome: "" }])).toBe("1 comment updated.");
  expect(moderationSummary([{ outcome: "" }, { outcome: "comment_conflict" }])).toBe(
    "1 of 2 comments updated. Review the results below.");
});
