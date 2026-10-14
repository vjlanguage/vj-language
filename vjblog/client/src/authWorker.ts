type WorkerRequest = {
  id: number;
  type: "login" | "session" | "request" | "logout";
  username?: string;
  password?: string;
  path?: string;
  method?: "POST" | "PATCH" | "DELETE";
  body?: unknown;
};

type WorkerError = { status: number; code: string; message: string };

const apiBaseUrl = import.meta.env.VITE_API_BASE_URL ?? "";
let accessToken = "";
let refreshToken = "";

function errorValue(status: number, payload: unknown, fallback: string): WorkerError {
  const body = payload as { error?: unknown; message?: unknown } | null;
  return {
    status,
    code: typeof body?.error === "string" ? body.error : "request_failed",
    message: typeof body?.message === "string" ? body.message : fallback,
  };
}

async function readResponse(response: Response): Promise<unknown> {
  try { return await response.json(); } catch { return null; }
}

async function fetchJson(path: string, init: RequestInit = {}): Promise<unknown> {
  const response = await fetch(`${apiBaseUrl}${path}`, {
    ...init,
    credentials: "omit",
    cache: "no-store",
  });
  const payload = await readResponse(response);
  if (!response.ok) throw errorValue(response.status, payload, `VJ Blog API returned ${response.status}`);
  return payload;
}

async function refreshAccess(): Promise<void> {
  if (!refreshToken) throw errorValue(401, { error: "refresh_invalid", message: "Authentication required." }, "Authentication required.");
  try {
    const payload = await fetchJson("/api/auth/refresh", {
      method: "POST",
      headers: { Accept: "application/json", "Content-Type": "application/json" },
      body: JSON.stringify({ refresh_token: refreshToken }),
    }) as { access_token?: unknown; refresh_token?: unknown };
    if (typeof payload.access_token !== "string" || typeof payload.refresh_token !== "string") {
      throw errorValue(503, null, "Authentication is temporarily unavailable.");
    }
    accessToken = payload.access_token;
    refreshToken = payload.refresh_token;
  } catch (reason) {
    accessToken = "";
    refreshToken = "";
    throw reason;
  }
}

async function authorizedFetch(path: string, method = "GET", body?: unknown): Promise<unknown> {
  if (!accessToken) await refreshAccess();
  const init: RequestInit = {
    method,
    headers: { Accept: "application/json", ...(body === undefined || body instanceof FormData ? {} : { "Content-Type": "application/json" }), Authorization: `Bearer ${accessToken}` },
    body: body === undefined ? undefined : body instanceof FormData ? body : JSON.stringify(body),
  };
  try {
    const response = await fetch(`${apiBaseUrl}${path}`, { ...init, credentials: "omit", cache: "no-store" });
    const payload = await readResponse(response);
    if (response.ok) return payload;
    if (response.status === 401 && (payload as { error?: unknown } | null)?.error === "access_expired") {
      await refreshAccess();
      const retry = await fetch(`${apiBaseUrl}${path}`, { ...init, headers: { ...init.headers, Authorization: `Bearer ${accessToken}` }, credentials: "omit", cache: "no-store" });
      const retryPayload = await readResponse(retry);
      if (retry.ok) return retryPayload;
      throw errorValue(retry.status, retryPayload, `VJ Blog API returned ${retry.status}`);
    }
    throw errorValue(response.status, payload, `VJ Blog API returned ${response.status}`);
  } catch (reason) {
    if (typeof reason === "object" && reason !== null && "status" in reason) throw reason;
    throw errorValue(0, null, "The VJ Blog API is unavailable.");
  }
}

async function handle(message: WorkerRequest): Promise<unknown> {
  if (message.type === "login") {
    const payload = await fetchJson("/api/auth/login", {
      method: "POST",
      headers: { Accept: "application/json", "Content-Type": "application/json" },
      body: JSON.stringify({ username: message.username ?? "", password: message.password ?? "" }),
    }) as { access_token?: unknown; refresh_token?: unknown; user?: unknown };
    if (typeof payload.access_token !== "string" || typeof payload.refresh_token !== "string") {
      throw errorValue(503, null, "Authentication is temporarily unavailable.");
    }
    accessToken = payload.access_token;
    refreshToken = payload.refresh_token;
    return { authenticated: true, user: payload.user };
  }
  if (message.type === "session") {
    if (!accessToken && !refreshToken) return { authenticated: false };
    try {
      return await authorizedFetch("/api/auth/session");
    } catch (reason) {
      const failure = reason as WorkerError;
      if (failure.status === 401) {
        accessToken = "";
        refreshToken = "";
        return { authenticated: false };
      }
      throw reason;
    }
  }
  if (message.type === "logout") {
    try {
      if (refreshToken) await fetchJson("/api/auth/logout", { method: "POST", headers: { Accept: "application/json", "Content-Type": "application/json" }, body: JSON.stringify({ refresh_token: refreshToken }) });
    } finally {
      accessToken = "";
      refreshToken = "";
    }
    return { ok: true };
  }
  return authorizedFetch(message.path ?? "", message.method ?? "GET", message.body);
}

self.addEventListener("message", (event: MessageEvent<WorkerRequest>) => {
  const message = event.data;
  void handle(message).then(
    (value) => self.postMessage({ id: message.id, ok: true, value }),
    (reason: WorkerError) => self.postMessage({ id: message.id, ok: false, error: reason }),
  );
});
