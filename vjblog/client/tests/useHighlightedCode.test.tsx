// @vitest-environment jsdom
import { act, cleanup, renderHook, waitFor } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";

const highlighterMock = vi.hoisted(() => ({ loadHighlighter: vi.fn() }));

vi.mock("../src/lib/highlighter", () => ({ loadHighlighter: highlighterMock.loadHighlighter }));

import { useHighlightedCode } from "../src/hooks/use-highlighted-code";

function createHighlighter() {
  return {
    highlight: vi.fn((source: string, state = 0) => ({
      lines: source.split("\n").map((line) => `<${line}>`),
      state: state + source.split("\n").length,
    })),
  };
}

afterEach(() => {
  cleanup();
  vi.clearAllMocks();
});

test("renders plain code while highlighting loads and trims a final newline", async () => {
  const highlighter = createHighlighter();
  highlighterMock.loadHighlighter.mockResolvedValue(highlighter);
  const { result } = renderHook(() => useHighlightedCode("const value = 1;\n", "typescript"));

  expect(result.current).toEqual(["const value = 1;"]);
  await waitFor(() => expect(result.current).toEqual(["<const value = 1;>"]));
  expect(highlighter.highlight).toHaveBeenCalledWith("const value = 1;", undefined);
});

test("highlights complete lines once and carries grammar state as new lines arrive", async () => {
  const highlighter = createHighlighter();
  highlighterMock.loadHighlighter.mockResolvedValue(highlighter);
  const { result, rerender } = renderHook(
    ({ code }) => useHighlightedCode(code, "ts"),
    { initialProps: { code: "first\nsecond" } },
  );
  await waitFor(() => expect(result.current).toEqual(["<first>", "<second>"]));
  expect(highlighter.highlight).toHaveBeenCalledWith("first", undefined);
  expect(highlighter.highlight).toHaveBeenCalledWith("second", 1);

  rerender({ code: "first\nsecond\nthird" });
  await waitFor(() => expect(result.current).toEqual(["<first>", "<second>", "<third>"]));
  expect(highlighterMock.loadHighlighter).toHaveBeenCalledExactlyOnceWith("ts");
  expect(highlighter.highlight).toHaveBeenLastCalledWith("third", 2);
});

test("ignores a language load that resolves after the code switches languages", async () => {
  let resolveOld!: (value: ReturnType<typeof createHighlighter>) => void;
  let resolveNew!: (value: ReturnType<typeof createHighlighter>) => void;
  const oldHighlighter = createHighlighter();
  const newHighlighter = createHighlighter();
  highlighterMock.loadHighlighter
    .mockImplementationOnce(() => new Promise((resolve) => { resolveOld = resolve; }))
    .mockImplementationOnce(() => new Promise((resolve) => { resolveNew = resolve; }));
  const { result, rerender } = renderHook(
    ({ language }) => useHighlightedCode("one\ntwo", language),
    { initialProps: { language: "typescript" } },
  );

  rerender({ language: "python" });
  await act(async () => { resolveOld(oldHighlighter); await Promise.resolve(); });
  expect(result.current).toEqual(["one", "two"]);
  await act(async () => { resolveNew(newHighlighter); await Promise.resolve(); });
  await waitFor(() => expect(result.current).toEqual(["<one>", "<two>"]));
  expect(oldHighlighter.highlight).not.toHaveBeenCalled();
  expect(newHighlighter.highlight).toHaveBeenCalled();
});

test("keeps plain code when a language highlighter cannot be loaded", async () => {
  highlighterMock.loadHighlighter.mockRejectedValue(new Error("language module unavailable"));
  const { result } = renderHook(() => useHighlightedCode("line one\nline two", "unsupported"));

  await waitFor(() => expect(highlighterMock.loadHighlighter).toHaveBeenCalledExactlyOnceWith("unsupported"));
  expect(result.current).toEqual(["line one", "line two"]);
});
