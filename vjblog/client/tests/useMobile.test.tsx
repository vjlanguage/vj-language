// @vitest-environment jsdom
import { act, cleanup, renderHook } from "@testing-library/react";
import { afterEach, expect, test, vi } from "vitest";
import { useIsMobile } from "../src/hooks/use-mobile";

const listeners = new Set<(event: MediaQueryListEvent) => void>();
const mediaQueryMock = {
  matches: false,
  media: "(max-width: 767px)",
  onchange: null,
  addEventListener: vi.fn((_type: string, listener: (event: MediaQueryListEvent) => void) => listeners.add(listener)),
  removeEventListener: vi.fn((_type: string, listener: (event: MediaQueryListEvent) => void) => listeners.delete(listener)),
  addListener: vi.fn(),
  removeListener: vi.fn(),
  dispatchEvent: vi.fn(() => true),
};
const mediaQuery = mediaQueryMock as unknown as MediaQueryList;

function setViewportWidth(width: number) {
  Object.defineProperty(window, "innerWidth", { configurable: true, value: width });
}

function dispatchBreakpointChange() {
  act(() => {
    for (const listener of listeners) listener(new Event("change") as MediaQueryListEvent);
  });
}

afterEach(() => {
  cleanup();
  listeners.clear();
  vi.clearAllMocks();
  vi.restoreAllMocks();
});

test("treats the 768px breakpoint as desktop and smaller widths as mobile", () => {
  setViewportWidth(768);
  vi.stubGlobal("matchMedia", vi.fn(() => mediaQuery));
  const { result, rerender } = renderHook(() => useIsMobile());
  expect(result.current).toBe(false);

  setViewportWidth(767);
  dispatchBreakpointChange();
  rerender();
  expect(result.current).toBe(true);
  expect(window.matchMedia).toHaveBeenCalledExactlyOnceWith("(max-width: 767px)");
});

test("updates the mobile state when the media query changes in either direction", () => {
  setViewportWidth(390);
  vi.stubGlobal("matchMedia", vi.fn(() => mediaQuery));
  const { result } = renderHook(() => useIsMobile());
  expect(result.current).toBe(true);

  setViewportWidth(1024);
  dispatchBreakpointChange();
  expect(result.current).toBe(false);
});

test("removes the media query listener when the component unmounts", () => {
  setViewportWidth(1200);
  vi.stubGlobal("matchMedia", vi.fn(() => mediaQuery));
  const { unmount } = renderHook(() => useIsMobile());
  const listener = mediaQueryMock.addEventListener.mock.calls[0][1];

  unmount();

  expect(mediaQueryMock.removeEventListener).toHaveBeenCalledExactlyOnceWith("change", listener);
});
