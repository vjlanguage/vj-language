import { expect, test } from "vitest";
import { canRetryWordPressAttachment, wordpressAttachmentExtension } from "../src/wordpressAttachment";

test("allows retries for reviewed files only when the importer is enabled", () => {
  expect(canRetryWordPressAttachment(true, "failed", "local_file")).toBe(true);
  expect(canRetryWordPressAttachment(true, "failed", "upload")).toBe(true);
  expect(canRetryWordPressAttachment(false, "failed", "upload")).toBe(false);
  expect(canRetryWordPressAttachment(true, "failed", "preflight")).toBe(false);
  expect(canRetryWordPressAttachment(true, "uploaded", "")).toBe(false);
});

test("normalizes an attachment suffix and rejects a missing suffix", () => {
  expect(wordpressAttachmentExtension("review.copy.PNG")).toBe("png");
  expect(wordpressAttachmentExtension("photo")).toBeUndefined();
  expect(wordpressAttachmentExtension("report.")).toBeUndefined();
});
