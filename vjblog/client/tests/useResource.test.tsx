// @vitest-environment jsdom
import { act, createElement } from "react";
import { createRoot, type Root } from "react-dom/client";
import { afterEach, expect, test, vi } from "vitest";
import { useResource } from "../src/useResource";

type Loader = () => Promise<unknown>;

function Probe({ loader, resourceKey, enabled = true }: { loader: Loader; resourceKey: string; enabled?: boolean }) {
  const resource = useResource(loader, resourceKey, enabled);
  return createElement("div", null,
    createElement("span", { "data-testid": "state" }, resource.loading ? "loading" : "settled"),
    createElement("span", { "data-testid": "data" }, String(resource.data ?? "")),
    createElement("span", { "data-testid": "error" }, String(resource.error ?? "")),
    createElement("button", { onClick: resource.retry }, "retry"),
  );
}

let root: Root | undefined;
let container: HTMLDivElement | undefined;

async function render(props: Parameters<typeof Probe>[0]) {
  container ??= document.createElement("div");
  root ??= createRoot(container);
  await act(async () => {
    root?.render(createElement(Probe, props));
    await Promise.resolve();
  });
}

afterEach(async () => {
  if (root) await act(async () => root?.unmount());
  root = undefined;
  container = undefined;
  vi.restoreAllMocks();
});

test("loads a resource and publishes its resolved value", async () => {
  let resolve!: (value: string) => void;
  const loader = vi.fn(() => new Promise<string>((done) => { resolve = done; }));

  await render({ loader, resourceKey: "post:1" });
  expect(container?.querySelector('[data-testid="state"]')?.textContent).toBe("loading");
  await act(async () => { resolve("post body"); await Promise.resolve(); });

  expect(container?.querySelector('[data-testid="data"]')?.textContent).toBe("post body");
  expect(container?.querySelector('[data-testid="state"]')?.textContent).toBe("settled");
});

test("does not start a disabled resource", async () => {
  const loader = vi.fn().mockResolvedValue("unused");

  await render({ loader, resourceKey: "post:1", enabled: false });

  expect(loader).not.toHaveBeenCalled();
  expect(container?.querySelector('[data-testid="state"]')?.textContent).toBe("settled");
  expect(container?.querySelector('[data-testid="data"]')?.textContent).toBe("");
});

test("retries after an error and displays the recovered value", async () => {
  const loader = vi.fn()
    .mockRejectedValueOnce(new Error("temporary failure"))
    .mockResolvedValueOnce("recovered");

  await render({ loader, resourceKey: "post:1" });
  await act(async () => { await Promise.resolve(); await Promise.resolve(); });
  expect(container?.querySelector('[data-testid="error"]')?.textContent).toBe("Error: temporary failure");
  const retry = container?.querySelector("button");
  await act(async () => { retry?.click(); await Promise.resolve(); await Promise.resolve(); });

  expect(loader).toHaveBeenCalledTimes(2);
  expect(container?.querySelector('[data-testid="data"]')?.textContent).toBe("recovered");
  expect(container?.querySelector('[data-testid="error"]')?.textContent).toBe("");
});

test("ignores a stale request that resolves after its resource key changes", async () => {
  let resolveOld!: (value: string) => void;
  const oldLoader = vi.fn(() => new Promise<string>((done) => { resolveOld = done; }));
  const newLoader = vi.fn().mockResolvedValue("new page");

  await render({ loader: oldLoader, resourceKey: "page:old" });
  await render({ loader: newLoader, resourceKey: "page:new" });
  await act(async () => { await Promise.resolve(); await Promise.resolve(); });
  expect(container?.querySelector('[data-testid="data"]')?.textContent).toBe("new page");

  await act(async () => { resolveOld("stale page"); await Promise.resolve(); });

  expect(container?.querySelector('[data-testid="data"]')?.textContent).toBe("new page");
});
