// @vitest-environment jsdom
import { act, cleanup, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test, vi } from "vitest";
import i18n, { i18nReady } from "../src/i18n";

afterEach(() => {
  cleanup();
  vi.unstubAllGlobals();
});

test("switches toolbar names in place and still applies Markdown formatting", async () => {
  vi.stubGlobal("Worker", class extends EventTarget {
    postMessage() {}
  });
  const { default: MarkdownEditor } = await import("../src/MarkdownEditor");
  await i18nReady;
  await i18n.changeLanguage("en");
  const change = vi.fn();
  const user = userEvent.setup();
  const { container } = render(<MarkdownEditor id="body" value="draft" onChange={change}
    onBusyChange={vi.fn()} onUploaded={vi.fn()} />);
  const field = container.querySelector("textarea")!;
  field.focus();
  field.setSelectionRange(0, 5);
  expect(screen.getByRole("button", { name: /Add bold text/ })).toBeTruthy();

  await act(async () => { await i18n.changeLanguage("zh-CN"); });
  expect(container.querySelector("textarea")).toBe(field);
  expect(field.value).toBe("draft");
  const bold = screen.getByRole("button", { name: /加粗文字/ });
  expect(bold.getAttribute("title")).toContain("加粗文字");
  await user.click(bold);
  expect(change).toHaveBeenCalledWith("**draft**");
});
