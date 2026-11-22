// @vitest-environment jsdom
import { afterEach, expect, test, vi } from "vitest";
import { StrictMode } from "react";

const root = vi.hoisted(() => ({ render: vi.fn() }));

vi.mock("react-dom/client", () => ({
  createRoot: vi.fn(() => root),
}));
vi.mock("../src/App", () => ({ default: () => null }));
vi.mock("../src/i18n", () => ({}));

afterEach(() => {
  document.body.innerHTML = "";
  vi.clearAllMocks();
  vi.resetModules();
});

test("mounts the app under React strict mode", async () => {
  document.body.innerHTML = '<div id="root"></div>';

  await import("../src/main");

  expect(root.render).toHaveBeenCalledOnce();
  const tree = root.render.mock.calls[0][0];
  expect(tree.type).toBe(StrictMode);
  expect(typeof tree.props.children.type).toBe("function");
});
