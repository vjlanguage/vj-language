import { afterEach, expect, test, vi } from "vitest";

type WorkerMessage = {
  id?: number;
  type?: string;
  ok?: boolean;
  value?: unknown;
  error?: { status: number; code: string; message: string };
};

function bootWorker(fetchMock: ReturnType<typeof vi.fn>) {
  const listeners = new Map<string, (event: { data: unknown }) => void>();
  const postMessage = vi.fn();
  let channel: TestBroadcastChannel | undefined;
  class TestBroadcastChannel extends EventTarget {
    constructor() { super(); channel = this; }
    postMessage = vi.fn();
  }
  vi.stubGlobal("self", {
    location: { href: "http://localhost:3101/", origin: "http://localhost:3101" },
    addEventListener: (name: string, listener: (event: { data: unknown }) => void) => listeners.set(name, listener),
    postMessage,
  });
  vi.stubGlobal("BroadcastChannel", TestBroadcastChannel);
  vi.stubGlobal("navigator", { locks: { request: (_name: string, callback: () => unknown) => callback() } });
  vi.stubGlobal("fetch", fetchMock);

  const dispatch = (message: Record<string, unknown>) => {
    listeners.get("message")?.({ data: message });
  };
  const waitForResult = async (id: number) => {
    await vi.waitFor(() => {
      expect(postMessage.mock.calls.some(([message]) => (message as WorkerMessage).id === id)).toBe(true);
    });
    return postMessage.mock.calls.map(([message]) => message as WorkerMessage).find((message) => message.id === id)!;
  };
  return { dispatch, postMessage, waitForResult, broadcastChannel: () => channel };
}

afterEach(() => {
  vi.unstubAllGlobals();
  vi.unstubAllEnvs();
  vi.resetModules();
});

test("restores a same-origin browser session in a fresh worker", async () => {
  const fetchMock = vi.fn().mockResolvedValue(Response.json({
    access_token: "restored-access",
    user: { id: "17", username: "admin", role: "admin", display_name: "Site admin" },
  }));
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "session" });
  const result = await worker.waitForResult(1);

  expect(result).toMatchObject({
    id: 1,
    ok: true,
    value: { authenticated: true, user: { id: "17", role: "admin" } },
  });
  expect(fetchMock).toHaveBeenCalledExactlyOnceWith("/api/auth/restore", expect.objectContaining({
    method: "POST",
    credentials: "same-origin",
    headers: expect.objectContaining({ "X-VJBlog-Auth": "browser" }),
    body: JSON.stringify({ expected_user_id: "" }),
  }));
});

test("does not restore a browser session after another tab signs out during refresh", async () => {
  let finishRestore!: (response: Response) => void;
  const restoreResponse = new Promise<Response>((resolve) => { finishRestore = resolve; });
  const fetchMock = vi.fn((input: RequestInfo | URL) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/restore") return restoreResponse;
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "session" });
  await vi.waitFor(() => expect(fetchMock).toHaveBeenCalledOnce());
  worker.broadcastChannel()!.dispatchEvent(new MessageEvent("message", { data: { type: "signedOut" } }));
  finishRestore(Response.json({ access_token: "stale-access", user: { id: "17" } }));

  expect(await worker.waitForResult(1)).toMatchObject({ id: 1, ok: true, value: { authenticated: false } });
  expect(worker.postMessage).toHaveBeenCalledWith({ type: "signedOut" });
});

test("rejects an incomplete authentication response instead of creating a partial session", async () => {
  const worker = bootWorker(vi.fn().mockResolvedValue(Response.json({
    access_token: "access-without-user",
    user: {},
  })));
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });

  expect(await worker.waitForResult(1)).toMatchObject({
    id: 1,
    ok: false,
    error: { status: 503, code: "request_failed", message: "Authentication is temporarily unavailable." },
  });
});

test("reports a rejected login request as an unavailable API", async () => {
  const worker = bootWorker(vi.fn().mockRejectedValue(new TypeError("Failed to fetch")));
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });

  expect(await worker.waitForResult(1)).toMatchObject({
    id: 1,
    ok: false,
    error: { status: 0, code: "request_failed", message: "The VJ Blog API is unavailable." },
  });
});

test("ends a restored session when the browser cookie is no longer valid", async () => {
  const fetchMock = vi.fn().mockResolvedValue(Response.json(
    { error: "session_changed", message: "Sign in again." },
    { status: 401 },
  ));
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "session" });

  expect(await worker.waitForResult(1)).toMatchObject({
    id: 1,
    ok: true,
    value: { authenticated: false },
  });
  expect(worker.postMessage).toHaveBeenCalledWith({ type: "signedOut" });
  expect(fetchMock).toHaveBeenCalledExactlyOnceWith("/api/auth/restore", expect.anything());
});

test("treats a server-side session change during logout as already signed out", async () => {
  const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "logout-access", user: { id: "17" } });
    if (path === "/api/auth/logout") return Response.json({ error: "session_changed" }, { status: 401 });
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  fetchMock.mockClear();
  worker.postMessage.mockClear();
  worker.dispatch({ id: 2, type: "logout" });

  expect(await worker.waitForResult(2)).toMatchObject({ id: 2, ok: true, value: { ok: true } });
  expect(worker.postMessage).toHaveBeenCalledWith({ type: "signedOut" });
  expect(fetchMock).toHaveBeenCalledOnce();
});

test("sends credentials only as bearer tokens for a separate API origin", async () => {
  vi.stubEnv("VITE_API_BASE_URL", "https://api.example.test");
  const fetchMock = vi.fn(async (input: RequestInfo | URL, init?: RequestInit) => {
    const url = new URL(String(input));
    if (url.pathname === "/api/auth/login") {
      return Response.json({ access_token: "remote-access", refresh_token: "remote-refresh", user: { id: "17" } });
    }
    if (url.pathname === "/api/auth/refresh") {
      return Response.json({ access_token: "remote-fresh", refresh_token: "remote-refresh-2", user: { id: "17" } });
    }
    if (url.pathname === "/api/v1/admin/posts") {
      if (new Headers(init?.headers).get("Authorization") === "Bearer remote-access") {
        return Response.json({ error: "access_expired" }, { status: 401 });
      }
      return Response.json({ items: [] });
    }
    throw new Error(`Unexpected request: ${String(input)} ${String(init?.method ?? "GET")}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  expect(await worker.waitForResult(1)).toMatchObject({ id: 1, ok: true, value: { authenticated: true } });
  worker.dispatch({ id: 2, type: "request", path: "/api/v1/admin/posts" });
  expect(await worker.waitForResult(2)).toMatchObject({ id: 2, ok: true, value: { items: [] } });

  expect(fetchMock).toHaveBeenCalledTimes(4);
  expect(fetchMock.mock.calls[0][0]).toBe("https://api.example.test/api/auth/login");
  expect(fetchMock.mock.calls[0][1]).toMatchObject({ credentials: "omit" });
  expect(new Headers(fetchMock.mock.calls[0][1]?.headers).has("X-VJBlog-Auth")).toBe(false);
  expect(fetchMock.mock.calls[2][0]).toBe("https://api.example.test/api/auth/refresh");
  expect(JSON.parse(String(fetchMock.mock.calls[2][1]?.body))).toEqual({ refresh_token: "remote-refresh" });
  expect(new Headers(fetchMock.mock.calls[3][1]?.headers).get("Authorization")).toBe("Bearer remote-fresh");
});

test("returns an authenticated session after a successful session endpoint response", async () => {
  const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "session-access", user: { id: "17" } });
    if (path === "/api/auth/session") return Response.json({ user: { id: "17", role: "admin" } });
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");
  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.postMessage.mockClear();
  worker.dispatch({ id: 2, type: "session" });

  expect(await worker.waitForResult(2)).toMatchObject({
    id: 2, ok: true, value: { authenticated: true, user: { id: "17", role: "admin" } },
  });
  expect(fetchMock.mock.calls.at(-1)?.[0]).toBe("/api/auth/session");
});

test("broadcasts a sign-out when another same-origin tab ends this session", async () => {
  const fetchMock = vi.fn().mockResolvedValue(Response.json({ access_token: "tab-access", user: { id: "17" } }));
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");
  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.postMessage.mockClear();

  worker.broadcastChannel()!.dispatchEvent(new MessageEvent("message", { data: { type: "signedOut" } }));

  expect(worker.postMessage).toHaveBeenCalledWith({ type: "signedOut" });
  worker.dispatch({ id: 2, type: "request", path: "/api/v1/admin/posts" });
  expect(await worker.waitForResult(2)).toMatchObject({ id: 2, ok: false, error: { status: 401, code: "session_changed" } });
});

test("ends the session when another tab signs in as a different account", async () => {
  const worker = bootWorker(vi.fn().mockResolvedValue(Response.json({ access_token: "tab-access", user: { id: "17" } })));
  await import("../src/authWorker");
  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.postMessage.mockClear();

  worker.broadcastChannel()!.dispatchEvent(new MessageEvent("message", { data: { type: "signedIn", userId: "18" } }));

  expect(worker.postMessage).toHaveBeenCalledWith({ type: "signedOut" });
});

test("maps an error response with invalid JSON to the endpoint fallback", async () => {
  const fetchMock = vi.fn().mockResolvedValue(new Response("not json", { status: 503 }));
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");
  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });

  expect(await worker.waitForResult(1)).toMatchObject({
    id: 1, ok: false, error: { status: 503, code: "request_failed", message: "VJ Blog API returned 503" },
  });
});

test("keeps the session when a non-expiry admin request fails", async () => {
  const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "admin-access", user: { id: "17" } });
    if (path === "/api/v1/admin/posts") return Response.json({ error: "forbidden", message: "Not allowed." }, { status: 403 });
    if (path === "/api/auth/session") return Response.json({ user: { id: "17" } });
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");
  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.dispatch({ id: 2, type: "request", path: "/api/v1/admin/posts" });

  expect(await worker.waitForResult(2)).toMatchObject({ id: 2, ok: false, error: { status: 403, code: "forbidden" } });
  worker.postMessage.mockClear();
  worker.dispatch({ id: 3, type: "session" });
  expect(await worker.waitForResult(3)).toMatchObject({ id: 3, ok: true, value: { authenticated: true } });
});

test("propagates a non-authentication session endpoint failure", async () => {
  const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "session-access", user: { id: "17" } });
    if (path === "/api/auth/session") return Response.json({ error: "backend_error" }, { status: 503 });
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");
  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.dispatch({ id: 2, type: "session" });

  expect(await worker.waitForResult(2)).toMatchObject({
    id: 2, ok: false, error: { status: 503, code: "backend_error" },
  });
});

test("reports logout failures other than an already-ended session", async () => {
  const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "logout-access", user: { id: "17" } });
    if (path === "/api/auth/logout") return Response.json({ error: "backend_error", message: "Logout is unavailable." }, { status: 503 });
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");
  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.postMessage.mockClear();
  worker.dispatch({ id: 2, type: "logout" });

  expect(await worker.waitForResult(2)).toMatchObject({
    id: 2, ok: false, error: { status: 503, code: "backend_error", message: "Logout is unavailable." },
  });
  expect(worker.postMessage).not.toHaveBeenCalledWith({ type: "signedOut" });
});

test("shares one access-token refresh across concurrent expired requests", async () => {
  let finishRestore!: (response: Response) => void;
  const restoreResponse = new Promise<Response>((resolve) => { finishRestore = resolve; });
  const fetchMock = vi.fn(async (input: RequestInfo | URL, init?: RequestInit) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") {
      return Response.json({ access_token: "expired-access", user: { id: "17" } });
    }
    if (path === "/api/auth/restore") return restoreResponse;
    if (path === "/api/v1/admin/one" || path === "/api/v1/admin/two") {
      if (new Headers(init?.headers).get("Authorization") === "Bearer expired-access") {
        return Response.json({ error: "access_expired", message: "Access token expired" }, { status: 401 });
      }
      return Response.json({ ok: true });
    }
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.postMessage.mockClear();

  const requests = Promise.all([
    (async () => { worker.dispatch({ id: 2, type: "request", path: "/api/v1/admin/one" }); return worker.waitForResult(2); })(),
    (async () => { worker.dispatch({ id: 3, type: "request", path: "/api/v1/admin/two" }); return worker.waitForResult(3); })(),
  ]);
  await vi.waitFor(() => {
    expect(fetchMock.mock.calls.filter(([input]) => new URL(String(input), "http://localhost:3101").pathname === "/api/auth/restore")).toHaveLength(1);
  });
  finishRestore(Response.json({ access_token: "fresh-access", user: { id: "17" } }));

  const results = await requests;
  expect(results).toEqual([
    { id: 2, ok: true, value: { ok: true } },
    { id: 3, ok: true, value: { ok: true } },
  ]);
  expect(fetchMock.mock.calls.filter(([input]) => new URL(String(input), "http://localhost:3101").pathname === "/api/auth/restore")).toHaveLength(1);
  expect(fetchMock.mock.calls.filter(([input, init]) =>
    new URL(String(input), "http://localhost:3101").pathname.startsWith("/api/v1/admin/") &&
    new Headers(init?.headers).get("Authorization") === "Bearer fresh-access",
  )).toHaveLength(2);
});

test("shares a failed session restore across requests and allows a later restore retry", async () => {
  let finishFirstRestore!: (response: Response) => void;
  const firstRestore = new Promise<Response>((resolve) => { finishFirstRestore = resolve; });
  let restoreAttempts = 0;
  const fetchMock = vi.fn(async (input: RequestInfo | URL, init?: RequestInit) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "expired-access", user: { id: "17" } });
    if (path === "/api/auth/restore") {
      restoreAttempts += 1;
      return restoreAttempts === 1
        ? firstRestore
        : Response.json({ access_token: "recovered-access", user: { id: "17" } });
    }
    if (path === "/api/v1/admin/one" || path === "/api/v1/admin/two" || path === "/api/v1/admin/after-recovery") {
      const authorization = new Headers(init?.headers).get("Authorization");
      if (authorization === "Bearer expired-access") {
        return Response.json({ error: "access_expired", message: "Access token expired" }, { status: 401 });
      }
      return Response.json({ ok: true });
    }
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.dispatch({ id: 2, type: "request", path: "/api/v1/admin/one" });
  worker.dispatch({ id: 3, type: "request", path: "/api/v1/admin/two" });
  await vi.waitFor(() => expect(restoreAttempts).toBe(1));
  finishFirstRestore(Response.json({ error: "restore_unavailable", message: "Session restore is temporarily unavailable." }, { status: 503 }));

  const [first, second] = await Promise.all([worker.waitForResult(2), worker.waitForResult(3)]);
  expect(first).toMatchObject({ id: 2, ok: false, error: { status: 503, code: "restore_unavailable" } });
  expect(second).toMatchObject({ id: 3, ok: false, error: { status: 503, code: "restore_unavailable" } });
  expect(restoreAttempts).toBe(1);

  worker.dispatch({ id: 4, type: "request", path: "/api/v1/admin/after-recovery" });
  expect(await worker.waitForResult(4)).toMatchObject({ id: 4, ok: true, value: { ok: true } });
  expect(restoreAttempts).toBe(2);
});

test("reuses a refreshed token when a concurrent request returns an old expiry response", async () => {
  let finishSlowRequest!: (response: Response) => void;
  const slowResponse = new Promise<Response>((resolve) => { finishSlowRequest = resolve; });
  let restoreAttempts = 0;
  const fetchMock = vi.fn(async (input: RequestInfo | URL, init?: RequestInit) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    const authorization = new Headers(init?.headers).get("Authorization");
    if (path === "/api/auth/login") return Response.json({ access_token: "expired-access", user: { id: "17" } });
    if (path === "/api/auth/restore") {
      restoreAttempts += 1;
      return Response.json({ access_token: "fresh-access", user: { id: "17" } });
    }
    if (path === "/api/v1/admin/slow") {
      return authorization === "Bearer expired-access" ? slowResponse : Response.json({ ok: true });
    }
    if (path === "/api/v1/admin/refreshing") {
      return authorization === "Bearer expired-access"
        ? Response.json({ error: "access_expired" }, { status: 401 })
        : Response.json({ ok: true });
    }
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.dispatch({ id: 2, type: "request", path: "/api/v1/admin/slow" });
  await vi.waitFor(() => expect(fetchMock.mock.calls.some(([input]) =>
    new URL(String(input), "http://localhost:3101").pathname === "/api/v1/admin/slow",
  )).toBe(true));

  worker.dispatch({ id: 3, type: "request", path: "/api/v1/admin/refreshing" });
  expect(await worker.waitForResult(3)).toMatchObject({ id: 3, ok: true, value: { ok: true } });
  expect(restoreAttempts).toBe(1);
  finishSlowRequest(Response.json({ error: "access_expired" }, { status: 401 }));

  expect(await worker.waitForResult(2)).toMatchObject({ id: 2, ok: true, value: { ok: true } });
  expect(restoreAttempts).toBe(1);
  expect(fetchMock.mock.calls.filter(([input, init]) =>
    new URL(String(input), "http://localhost:3101").pathname === "/api/v1/admin/slow" &&
    new Headers(init?.headers).get("Authorization") === "Bearer fresh-access",
  )).toHaveLength(1);
});

test("rejects a refresh token response that belongs to a different account", async () => {
  vi.stubEnv("VITE_API_BASE_URL", "https://api.example.test");
  let privateRequests = 0;
  const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
    const path = new URL(String(input)).pathname;
    if (path === "/api/auth/login") return Response.json({
      access_token: "expired-access", refresh_token: "refresh-17", user: { id: "17" },
    });
    if (path === "/api/v1/admin/private") {
      privateRequests += 1;
      return Response.json({ error: "access_expired" }, { status: 401 });
    }
    if (path === "/api/auth/refresh") return Response.json({
      access_token: "other-account-access", refresh_token: "refresh-18", user: { id: "18" },
    });
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");
  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);

  worker.dispatch({ id: 2, type: "request", path: "/api/v1/admin/private" });

  expect(await worker.waitForResult(2)).toMatchObject({
    id: 2, ok: false, error: { status: 401, code: "session_changed" },
  });
  expect(privateRequests).toBe(1);
  expect(worker.postMessage).toHaveBeenCalledWith({ type: "signedOut" });
});

test("sends media uploads as authenticated multipart without overriding the browser boundary", async () => {
  const fetchMock = vi.fn(async (input: RequestInfo | URL, init?: RequestInit) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "media-access", user: { id: "17" } });
    if (path === "/api/v1/admin/media") return Response.json({ media: [{ id: "52" }] });
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  fetchMock.mockClear();
  worker.dispatch({
    id: 2,
    type: "request",
    path: "/api/v1/admin/media",
    method: "POST",
    multipart: [["file", new File(["image bytes"], "cover.png", { type: "image/png" })]],
  });

  expect(await worker.waitForResult(2)).toMatchObject({ id: 2, ok: true, value: { media: [{ id: "52" }] } });
  expect(fetchMock).toHaveBeenCalledOnce();
  const [input, init] = fetchMock.mock.calls[0];
  expect(new URL(String(input), "http://localhost:3101").pathname).toBe("/api/v1/admin/media");
  expect(init?.credentials).toBe("omit");
  expect(new Headers(init?.headers).get("Authorization")).toBe("Bearer media-access");
  expect(new Headers(init?.headers).has("Content-Type")).toBe(false);
  expect((init?.body as FormData).get("file")).toBeInstanceOf(File);
});

test("returns private media as a blob and rejects paths outside the private attachment route", async () => {
  const fetchMock = vi.fn(async (input: RequestInfo | URL, init?: RequestInit) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "attachment-access", user: { id: "17" } });
    if (path === "/media/private/52") return new Response(new Blob(["private image"], { type: "image/png" }));
    throw new Error(`Unexpected request: ${path} ${String(init?.method ?? "GET")}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  fetchMock.mockClear();
  worker.dispatch({ id: 2, type: "request", path: "/media/private/52", binary: true });

  const binary = await worker.waitForResult(2);
  expect(binary).toMatchObject({ id: 2, ok: true });
  expect(binary.value).toBeInstanceOf(Blob);
  expect(await (binary.value as Blob).text()).toBe("private image");
  const [input, init] = fetchMock.mock.calls[0];
  expect(new URL(String(input), "http://localhost:3101").pathname).toBe("/media/private/52");
  expect(new Headers(init?.headers).get("Authorization")).toBe("Bearer attachment-access");
  expect(init?.redirect).toBe("error");

  fetchMock.mockClear();
  worker.dispatch({ id: 3, type: "request", path: "/media/private/../52", binary: true });
  expect(await worker.waitForResult(3)).toMatchObject({
    id: 3,
    ok: false,
    error: { status: 400, code: "request_failed", message: "Invalid private attachment path." },
  });
  expect(fetchMock).not.toHaveBeenCalled();
});

test("does not publish an in-flight admin response after logout invalidates the session", async () => {
  let finishAdminRequest!: (response: Response) => void;
  const adminResponse = new Promise<Response>((resolve) => { finishAdminRequest = resolve; });
  const fetchMock = vi.fn(async (input: RequestInfo | URL) => {
    const path = new URL(String(input), "http://localhost:3101").pathname;
    if (path === "/api/auth/login") return Response.json({ access_token: "session-access", user: { id: "17" } });
    if (path === "/api/auth/logout") return Response.json({ ok: true });
    if (path === "/api/v1/admin/private") return adminResponse;
    throw new Error(`Unexpected request: ${path}`);
  });
  const worker = bootWorker(fetchMock);
  await import("../src/authWorker");

  worker.dispatch({ id: 1, type: "login", username: "admin", password: "secret" });
  await worker.waitForResult(1);
  worker.dispatch({ id: 2, type: "request", path: "/api/v1/admin/private" });
  await vi.waitFor(() => {
    expect(fetchMock.mock.calls.some(([input]) =>
      new URL(String(input), "http://localhost:3101").pathname === "/api/v1/admin/private",
    )).toBe(true);
  });

  worker.dispatch({ id: 3, type: "logout" });
  expect(await worker.waitForResult(3)).toMatchObject({ id: 3, ok: true, value: { ok: true } });
  finishAdminRequest(Response.json({ secret: "stale session data" }));

  expect(await worker.waitForResult(2)).toMatchObject({
    id: 2,
    ok: false,
    error: { status: 401, code: "session_changed" },
  });
  worker.dispatch({ id: 4, type: "session" });
  expect(await worker.waitForResult(4)).toMatchObject({ id: 4, ok: true, value: { authenticated: false } });
  expect(fetchMock.mock.calls.filter(([input]) =>
    new URL(String(input), "http://localhost:3101").pathname === "/api/auth/restore",
  )).toHaveLength(0);
});
