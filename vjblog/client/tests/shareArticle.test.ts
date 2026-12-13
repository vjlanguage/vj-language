import { afterEach, expect, test, vi } from "vitest";
import { shareArticle } from "../src/shareArticle";

afterEach(() => vi.unstubAllGlobals());

test("uses native sharing when the browser provides it", async () => {
  const share = vi.fn(async () => undefined);
  const writeText = vi.fn(async () => undefined);
  vi.stubGlobal("navigator", { share, clipboard: { writeText } });

  await expect(shareArticle("Article", "https://blog.example/posts/example")).resolves.toBe("shared");
  expect(share).toHaveBeenCalledWith({ title: "Article", url: "https://blog.example/posts/example" });
  expect(writeText).not.toHaveBeenCalled();
});

test("copies the article link when native sharing is unavailable", async () => {
  const writeText = vi.fn(async () => undefined);
  vi.stubGlobal("navigator", { clipboard: { writeText } });

  await expect(shareArticle("Article", "https://blog.example/posts/example")).resolves.toBe("copied");
  expect(writeText).toHaveBeenCalledWith("https://blog.example/posts/example");
});
