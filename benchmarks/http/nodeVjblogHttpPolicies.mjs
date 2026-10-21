import { randomUUID } from "node:crypto";

function firstHeader(request, name) {
  for (let i = 0; i < request.rawHeaders.length; i += 2) {
    if (request.rawHeaders[i].toLowerCase() === name) return request.rawHeaders[i + 1].trim();
  }
  return "";
}
function safeId(value) { return /^[0-9a-zA-Z._-]{1,128}$/.test(value); }
export function blogEnvironment(env) { return String(env.VJ_ENV ?? "development").trim().toLowerCase() || "development"; }
export function blogHttpPolicies(env = process.env) {
  const environment = blogEnvironment(env), production = ["production", "prod"].includes(environment);
  const corsOrigin = String(env.VJBLOG_CORS_ORIGIN ?? "").trim();
  const maximum = /^[0-9]+$/.test(String(env.VJBLOG_RATE_LIMIT_MAX_REQUESTS ?? "")) &&
    Number(env.VJBLOG_RATE_LIMIT_MAX_REQUESTS) > 0 && Number(env.VJBLOG_RATE_LIMIT_MAX_REQUESTS) <= 2147483647
    ? Number(env.VJBLOG_RATE_LIMIT_MAX_REQUESTS) : 100;
  const rates = new Map();
  return (request, response, next) => {
    const supplied = firstHeader(request, "x-request-id"), correlation = firstHeader(request, "x-correlation-id");
    const id = safeId(supplied) ? supplied : safeId(correlation) ? correlation : randomUUID();
    const origin = firstHeader(request, "origin"), host = firstHeader(request, "host").toLowerCase();
    response.set({ "X-Request-ID": id, "Cache-Control": "no-store, max-age=0, must-revalidate",
      "X-Content-Type-Options": "nosniff", "X-Frame-Options": "SAMEORIGIN",
      "Referrer-Policy": "strict-origin-when-cross-origin", "Permissions-Policy": "camera=(), microphone=(), geolocation=()" });
    if (production) response.set("Strict-Transport-Security", "max-age=31536000; includeSubDomains");
    if (corsOrigin && origin === corsOrigin) response.set({ "Access-Control-Allow-Origin": corsOrigin,
      "Access-Control-Allow-Methods": "GET, POST, PATCH, DELETE, OPTIONS",
      "Access-Control-Allow-Headers": "Accept, Content-Type, Authorization, X-Request-ID",
      "Access-Control-Max-Age": "86400", Vary: "Origin" });
    const error = (status, code, message) => response.status(status).json({ error: code, message });
    const allowed = !origin || (corsOrigin ? origin === corsOrigin : !production && /^http:\/\/(?:localhost|127\.0\.0\.1|\[::1\])(?::|$)/i.test(origin));
    if (!allowed) return error(403, "origin_not_allowed", "The request origin is not allowed.");
    const local = host === "::1" || /^(?:localhost|127\.0\.0\.1|\[::1\])(?::|$)/.test(host);
    if (production && !request.secure && !local) return error(400, "https_required", "HTTPS is required for API requests outside localhost.");
    const now = Date.now(), key = request.socket.remoteAddress;
    let bucket = rates.get(key);
    if (!bucket || now - bucket.started >= 60000) {
      bucket = { started: now, count: 0 }; rates.set(key, bucket);
    }
    if (bucket.count >= maximum) {
      response.set("Retry-After", String(Math.ceil((60000 - (now - bucket.started)) / 1000)));
      return error(429, "rate_limited", "Too many requests, please try again later");
    }
    bucket.count++;
    if (request.method === "OPTIONS" && corsOrigin && origin === corsOrigin) return response.status(204).end();
    return next();
  };
}

export function blogRouteRegistration(app) {
  const paths = new Set();
  const methodError = (_request, response) => response.status(405).json({ error: "method_not_allowed", message: "The request method is not allowed for this resource." });
  const owner = {};
  for (const method of ["get", "post", "patch", "delete"]) {
    owner[method] = (path, ...handlers) => {
      if (!paths.has(path)) { paths.add(path); app.head(path, methodError); }
      app[method](path, ...handlers);
    };
  }
  owner.finish = () => {
    app.all([...paths], methodError);
    app.use((_request, response) => response.status(404).json({ error: "not_found", message: "The requested resource was not found." }));
  };
  return owner;
}
