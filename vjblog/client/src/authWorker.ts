type WorkerRequest = {
  id: number;
  type: "login" | "session" | "request" | "logout";
  username?: string;
  password?: string;
  path?: string;
  method?: "POST" | "PATCH" | "DELETE";
  body?: unknown;
  multipart?: [string, FormDataEntryValue][];
  binary?: boolean;
};

type WorkerError = { status: number; code: string; message: string };
type TokenResponse = { access_token?: unknown; refresh_token?: unknown; user?: { id?: unknown } };

const apiBaseUrl = import.meta.env.VITE_API_BASE_URL ?? "";
const browserAuth = new URL(apiBaseUrl || "/", self.location.href).origin === self.location.origin;
const sessionEvents = browserAuth ? new BroadcastChannel("vjblog-browser-session") : null;
let accessToken = "";
let refreshToken = "";
let refreshInFlight: Promise<TokenResponse> | null = null;
let userId = "";
let sessionVersion = 0;
let requiresLogin = false;

function endSession() {
  sessionVersion += 1;
  accessToken = "";
  refreshToken = "";
  userId = "";
  requiresLogin = true;
  self.postMessage({ type: "signedOut" });
}

sessionEvents?.addEventListener("message", (event: MessageEvent<{ type: string; userId?: string }>) => {
  if (event.data.type === "signedOut" || (userId && event.data.type === "signedIn" && event.data.userId !== userId)) {
    endSession();
  }
});

function errorValue(status: number, payload: unknown, fallback: string): WorkerError {
  const body = payload as { error?: unknown; message?: unknown } | null;
  return {
    status,
    code: typeof body?.error === "string" ? body.error : "request_failed",
    message: typeof body?.message === "string" ? body.message : fallback,
  };
}

async function fetchJson(path: string, init: RequestInit, binary = false): Promise<unknown> {
  let response: Response;
  try {
    response = await fetch(binary ? path : `${apiBaseUrl}${path}`, { credentials: "omit", cache: "no-store", ...init });
  } catch {
    throw errorValue(0, null, "The VJ Blog API is unavailable.");
  }
  if (response.ok && binary) return response.blob();
  const payload = await response.json().catch(() => null);
  if (!response.ok) throw errorValue(response.status, payload, `VJ Blog API returned ${response.status}`);
  return payload;
}

function authMutation(path: string, body: object): Promise<unknown> {
  const headers: Record<string, string> = { Accept: "application/json", "Content-Type": "application/json" };
  if (browserAuth) headers["X-VJBlog-Auth"] = "browser";
  const send = () => fetchJson(path, {
    method: "POST",
    credentials: browserAuth ? "same-origin" : "omit",
    headers,
    body: JSON.stringify(body),
  });
  if (browserAuth) return navigator.locks.request("vjblog-refresh-cookie", send);
  return send();
}

function receiveTokens(payload: TokenResponse): void {
  if (typeof payload?.access_token !== "string" || typeof payload.user?.id !== "string" || (!browserAuth && typeof payload.refresh_token !== "string")) {
    throw errorValue(503, null, "Authentication is temporarily unavailable.");
  }
  accessToken = payload.access_token;
  userId = payload.user.id;
  if (typeof payload.refresh_token === "string") refreshToken = payload.refresh_token;
}

function sessionChanged(): WorkerError {
  return errorValue(401, { error: "session_changed" }, "The browser session changed. Sign in again.");
}

function refreshAccess(): Promise<TokenResponse> {
  if (requiresLogin || (!browserAuth && !refreshToken)) return Promise.reject(sessionChanged());
  const version = sessionVersion;
  const expectedUser = userId;
  refreshInFlight ??= authMutation(browserAuth ? "/api/auth/restore" : "/api/auth/refresh", browserAuth ? { expected_user_id: expectedUser } : { refresh_token: refreshToken })
    .then((response) => {
      if (version !== sessionVersion) throw sessionChanged();
      const payload = response as TokenResponse;
      if (expectedUser && payload?.user?.id !== expectedUser) throw sessionChanged();
      receiveTokens(payload);
      return payload;
    })
    .catch((failure: WorkerError) => {
      if (version === sessionVersion && failure.code === "session_changed") endSession();
      throw failure;
    })
    .finally(() => { refreshInFlight = null; });
  return refreshInFlight;
}

async function authorizedFetch(path: string, method = "GET", body?: unknown, binary = false): Promise<unknown> {
  const version = sessionVersion;
  if (!accessToken) await refreshAccess();
  if (version !== sessionVersion) throw sessionChanged();
  const sentToken = accessToken;
  const multipart = body instanceof FormData;
  const send = (token: string) => fetchJson(path, {
    method,
    headers: {
      Accept: binary ? "*/*" : "application/json",
      ...(body === undefined || multipart ? {} : { "Content-Type": "application/json" }),
      Authorization: `Bearer ${token}`,
    },
    body: body === undefined ? undefined : multipart ? body : JSON.stringify(body),
    ...(binary && { redirect: "error" }),
  }, binary);
  try {
    const result = await send(sentToken);
    if (version !== sessionVersion) throw sessionChanged();
    return result;
  } catch (reason) {
    const failure = reason as WorkerError;
    if (version !== sessionVersion) throw sessionChanged();
    if (failure.status !== 401 || failure.code !== "access_expired") throw reason;
    if (!accessToken || accessToken === sentToken) await refreshAccess();
    if (version !== sessionVersion) throw sessionChanged();
    const result = await send(accessToken);
    if (version !== sessionVersion) throw sessionChanged();
    return result;
  }
}

async function handle(message: WorkerRequest): Promise<unknown> {
  if (message.type === "login") {
    const payload = await authMutation("/api/auth/login", {
      username: message.username ?? "",
      password: message.password ?? "",
    }) as TokenResponse;
    receiveTokens(payload);
    sessionVersion += 1;
    requiresLogin = false;
    sessionEvents?.postMessage({ type: "signedIn", userId });
    return { authenticated: true, user: payload.user };
  }
  if (message.type === "session") {
    const version = sessionVersion;
    try {
      if (!accessToken) {
        const payload = await refreshAccess();
        return { authenticated: true, user: payload.user };
      }
      const payload = await authorizedFetch("/api/auth/session") as { user: unknown };
      return { authenticated: true, user: payload.user };
    } catch (reason) {
      if ((reason as WorkerError).status !== 401) throw reason;
      if (version === sessionVersion) {
        accessToken = "";
        refreshToken = "";
      }
      return { authenticated: false };
    }
  }
  if (message.type === "logout") {
    if (!requiresLogin && (browserAuth || refreshToken)) {
      try {
        await authMutation("/api/auth/logout", browserAuth ? { expected_user_id: userId } : { refresh_token: refreshToken });
        sessionEvents?.postMessage({ type: "signedOut" });
      } catch (reason) {
        if ((reason as WorkerError).code !== "session_changed") throw reason;
      }
    }
    endSession();
    return { ok: true };
  }
  let body = message.body;
  if (message.multipart) {
    const form = new FormData();
    for (const [key, value] of message.multipart) form.append(key, value);
    body = form;
  }
  if (message.binary && !/^\/media\/private\/[1-9][0-9]*$/.test(message.path ?? "")) {
    throw errorValue(400, null, "Invalid private attachment path.");
  }
  return authorizedFetch(message.path ?? "", message.method ?? "GET", body, message.binary);
}

self.addEventListener("message", (event: MessageEvent<WorkerRequest>) => {
  const message = event.data;
  void handle(message).then(
    (value) => self.postMessage({ id: message.id, ok: true, value }),
    (reason: WorkerError) => self.postMessage({ id: message.id, ok: false, error: reason }),
  );
});
