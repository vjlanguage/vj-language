import { createHash, createPrivateKey, createPublicKey, generateKeyPairSync, randomBytes, randomUUID, sign, verify } from "node:crypto";
import bcrypt from "bcryptjs";

const privateKeyPrefix = Buffer.from("302e020100300506032b657004220420", "hex");
const publicKeyPrefix = Buffer.from("302a300506032b6570032100", "hex");

function normalizedEnvironment(value) {
  return String(value ?? "development").trim().toLowerCase() || "development";
}

function numericEnv(env, name, fallback) {
  const value = Number(env[name]);
  return Number.isSafeInteger(value) && value > 0 ? value : fallback;
}

function keyPairFromEnvironment(env) {
  let privateHex = String(env.VJBLOG_JWT_PRIVATE_KEY_HEX ?? "").trim();
  let publicHex = String(env.VJBLOG_JWT_PUBLIC_KEY_HEX ?? "").trim();
  let allowEphemeral = normalizedEnvironment(env.VJ_ENV) !== "production" && normalizedEnvironment(env.VJ_ENV) !== "prod";
  if (env.VJBLOG_JWT_ALLOW_EPHEMERAL === "0" || env.VJBLOG_JWT_ALLOW_EPHEMERAL === "false") allowEphemeral = false;
  if (!privateHex && !publicHex && allowEphemeral) {
    const pair = generateKeyPairSync("ed25519");
    const privateJwk = pair.privateKey.export({ format: "jwk" });
    const publicJwk = pair.publicKey.export({ format: "jwk" });
    const seed = Buffer.from(privateJwk.d, "base64url");
    const publicBytes = Buffer.from(publicJwk.x, "base64url");
    privateHex = Buffer.concat([seed, publicBytes]).toString("hex");
    publicHex = publicBytes.toString("hex");
  }
  return { privateHex, publicHex, allowEphemeral };
}

function jwtConfig(env) {
  const keys = keyPairFromEnvironment(env);
  return {
    algorithm: String(env.VJBLOG_JWT_ALGORITHM ?? "EdDSA").trim() || "EdDSA",
    activeKid: String(env.VJBLOG_JWT_ACTIVE_KID ?? "default").trim() || "default",
    issuer: String(env.VJBLOG_JWT_ISSUER ?? "vjblog").trim() || "vjblog",
    audience: String(env.VJBLOG_JWT_AUDIENCE ?? "vjblog-api").trim() || "vjblog-api",
    accessTtlSeconds: numericEnv(env, "VJBLOG_JWT_ACCESS_TTL_SECONDS", 900),
    refreshTtlSeconds: numericEnv(env, "VJBLOG_JWT_REFRESH_TTL_SECONDS", 2592000),
    clockSkewSeconds: Number(env.VJBLOG_JWT_CLOCK_SKEW_SECONDS) || 30,
    privateHex: keys.privateHex,
    publicHex: keys.publicHex,
    previousKid: String(env.VJBLOG_JWT_PREVIOUS_KID ?? "").trim(),
    previousPublicHex: String(env.VJBLOG_JWT_PREVIOUS_PUBLIC_KEY_HEX ?? "").trim(),
    rotationStartedAt: Number(env.VJBLOG_JWT_ROTATION_STARTED_AT) || 0,
    allowEphemeral: keys.allowEphemeral,
  };
}

function jwtConfigIsReady(config, environment) {
  if (config.algorithm !== "EdDSA" || !config.activeKid || !config.issuer || !config.audience) return false;
  if (config.accessTtlSeconds < 60 || config.accessTtlSeconds > 3600) return false;
  if (config.refreshTtlSeconds < config.accessTtlSeconds || config.refreshTtlSeconds > 31536000) return false;
  if (config.clockSkewSeconds < 0 || config.clockSkewSeconds > 300) return false;
  const privateReady = /^[0-9a-fA-F]{128}$/.test(config.privateHex);
  const publicReady = /^[0-9a-fA-F]{64}$/.test(config.publicHex);
  const previousReady = config.previousKid.length > 0 && /^[0-9a-fA-F]{64}$/.test(config.previousPublicHex);
  const noPrevious = !config.previousKid && !config.previousPublicHex && config.rotationStartedAt === 0;
  if ((!previousReady && !noPrevious) || (previousReady && config.previousKid === config.activeKid)) return false;
  return normalizedEnvironment(environment) === "production" || normalizedEnvironment(environment) === "prod"
    ? privateReady && publicReady
    : (privateReady && publicReady) || config.allowEphemeral;
}

function publicKeyFor(config, kid, now) {
  if (kid === config.activeKid && /^[0-9a-fA-F]{64}$/.test(config.publicHex)) return config.publicHex;
  if (kid !== config.previousKid || !/^[0-9a-fA-F]{64}$/.test(config.previousPublicHex) || config.rotationStartedAt <= 0) return "";
  const end = config.rotationStartedAt + config.accessTtlSeconds + config.clockSkewSeconds;
  return now >= config.rotationStartedAt - config.clockSkewSeconds && now <= end ? config.previousPublicHex : "";
}

function b64url(value) {
  return Buffer.from(value).toString("base64url");
}

function privateKey(config) {
  const seed = Buffer.from(config.privateHex.slice(0, 64), "hex");
  return createPrivateKey({ key: Buffer.concat([privateKeyPrefix, seed]), format: "der", type: "pkcs8" });
}

function publicKey(hex) {
  return createPublicKey({ key: Buffer.concat([publicKeyPrefix, Buffer.from(hex, "hex")]), format: "der", type: "spki" });
}

function issueAccessToken(config, user, now = Math.floor(Date.now() / 1000)) {
  const header = { alg: "EdDSA", typ: "JWT", kid: config.activeKid };
  const payload = {
    iss: config.issuer,
    sub: String(user.id),
    aud: config.audience,
    iat: now,
    nbf: now,
    exp: now + config.accessTtlSeconds,
    jti: randomUUID(),
    role: user.role,
    ver: Number(user.auth_version ?? 0),
    typ: "access",
  };
  const input = `${b64url(JSON.stringify(header))}.${b64url(JSON.stringify(payload))}`;
  return `${input}.${sign(null, Buffer.from(input), privateKey(config)).toString("base64url")}`;
}

function validateAccessToken(config, token, now = Math.floor(Date.now() / 1000)) {
  const invalid = code => ({ ok: false, code });
  const parts = String(token).split(".");
  if (parts.length !== 3 || parts.some(part => !part)) return invalid("format");
  let header;
  let payload;
  try {
    header = JSON.parse(Buffer.from(parts[0], "base64url").toString("utf8"));
    payload = JSON.parse(Buffer.from(parts[1], "base64url").toString("utf8"));
  } catch {
    return invalid("format");
  }
  if (header.alg !== "EdDSA" || typeof header.kid !== "string" || !header.kid) return invalid("kid");
  const publicHex = publicKeyFor(config, header.kid, now);
  if (!publicHex) return invalid("key");
  let validSignature = false;
  try {
    validSignature = verify(null, Buffer.from(`${parts[0]}.${parts[1]}`), publicKey(publicHex), Buffer.from(parts[2], "base64url"));
  } catch {
    return invalid("format");
  }
  if (!validSignature) return invalid("signature");
  if (payload.iss !== config.issuer || payload.aud !== config.audience) return invalid("claims");
  const skew = config.clockSkewSeconds;
  if (!Number.isInteger(payload.exp) || now - skew >= payload.exp) return invalid("expired");
  if (!Number.isInteger(payload.nbf) || now + skew < payload.nbf) return invalid("not_active");
  if (!Number.isInteger(payload.iat) || payload.iat > now + skew) return invalid("issued_at");
  if (payload.typ !== "access" || payload.sub == null || payload.jti == null || payload.role == null || payload.nbf == null || payload.ver == null) return invalid("required_claim");
  const userId = Number(payload.sub);
  if (!Number.isSafeInteger(userId) || userId <= 0 || !String(payload.jti) || !["admin", "editor"].includes(payload.role) || !Number.isSafeInteger(Number(payload.ver)) || Number(payload.ver) < 0) return invalid("payload");
  return { ok: true, code: "ok", userId, role: payload.role, authVersion: Number(payload.ver) };
}

function opaqueToken() {
  return randomBytes(48).toString("base64url").slice(0, 63);
}

function tokenHash(token) {
  return createHash("sha256").update(token).digest("hex");
}

function isoUtc(timestampSeconds) {
  return new Date(timestampSeconds * 1000).toISOString().slice(0, 19).replace("T", " ");
}

function error(response, status, code, message) {
  return response.status(status).json({ error: code, message });
}

function bodyObject(request) {
  const contentType = String(request.get("content-type") ?? "").toLowerCase();
  return contentType.includes("application/json") && request.body && typeof request.body === "object" && !Array.isArray(request.body)
    ? request.body
    : null;
}

function bearer(request) {
  const header = String(request.get("authorization") ?? "").trim();
  const match = header.match(/^Bearer ([^\s]+)$/i);
  return match?.[1] ?? "";
}

async function userById(readOne, userId) {
  return await readOne(`SELECT users.id, users.username, users.role, users.display_name, users.bio,
      users.website_url, users.github_url, users.x_url, users.avatar_media_id,
      users.is_active, users.auth_version
    FROM users WHERE users.id = ? LIMIT 1`, [userId]) ?? null;
}

function publicUser(user) {
  return {
    id: String(user.id), username: user.username, role: user.role,
    display_name: user.display_name ?? "", bio: user.bio ?? "",
    website_url: user.website_url ?? "", github_url: user.github_url ?? "",
    x_url: user.x_url ?? "", avatar_media_id: String(user.avatar_media_id ?? 0),
    is_active: String(user.is_active ?? 1),
  };
}

function userIsActive(user) {
  return user && Number(user.is_active) !== 0;
}

async function createRefreshToken(write, token, familyId, userId, ttlSeconds) {
  const expiresAt = isoUtc(Math.floor(Date.now() / 1000) + ttlSeconds);
  await write(`INSERT INTO refresh_tokens (token_hash, family_id, user_id, expires_at, created_ip, user_agent)
    VALUES (?, ?, ?, ?, '', '')`, [tokenHash(token), familyId, userId, expiresAt]);
}

async function activeRefreshToken(readOne, token) {
  if (!token) return null;
  return await readOne(`SELECT id, family_id, user_id FROM refresh_tokens
    WHERE token_hash = ? AND used_at = '' AND revoked_at = ''
    AND expires_at > CURRENT_TIMESTAMP LIMIT 1`, [tokenHash(token)]) ?? null;
}

async function rotateRefreshToken(withTransaction, presented, replacement, ttlSeconds) {
  const presentedHash = tokenHash(presented);
  const replacementHash = tokenHash(replacement);
  return withTransaction(async lease => {
    const row = await lease.get(`SELECT id, family_id, user_id FROM refresh_tokens
      WHERE token_hash = ? AND used_at = '' AND revoked_at = ''
      AND expires_at > CURRENT_TIMESTAMP LIMIT 1`, [presentedHash]);
    if (!row) {
      const replay = await lease.get("SELECT family_id FROM refresh_tokens WHERE token_hash = ? LIMIT 1", [presentedHash]);
      if (replay?.family_id) {
        await lease.run("UPDATE refresh_tokens SET revoked_at = CURRENT_TIMESTAMP WHERE family_id = ? AND revoked_at = ''", [replay.family_id]);
      }
      return null;
    }
    const user = await userById((sql, params) => lease.get(sql, params), row.user_id);
    if (!userIsActive(user)) {
      await lease.run("UPDATE refresh_tokens SET revoked_at = CURRENT_TIMESTAMP WHERE user_id = ? AND revoked_at = ''", [row.user_id]);
      return null;
    }
    const marked = await lease.run(`UPDATE refresh_tokens SET used_at = CURRENT_TIMESTAMP, replaced_by_hash = ?
      WHERE id = ? AND used_at = '' AND revoked_at = ''`, [replacementHash, row.id]);
    if (marked.changes !== 1) throw new Error("refresh token rotation lost its active row");
    const expiresAt = isoUtc(Math.floor(Date.now() / 1000) + ttlSeconds);
    await lease.run(`INSERT INTO refresh_tokens (token_hash, family_id, user_id, expires_at, created_ip, user_agent)
      VALUES (?, ?, ?, ?, '', '')`, [replacementHash, row.family_id, row.user_id, expiresAt]);
    return { ...row, user };
  });
}

export function registerAuthHandlers(app, { readOne, write, withTransaction, env = process.env }) {
  const config = jwtConfig(env);
  const ready = jwtConfigIsReady(config, env.VJ_ENV);

  async function authenticatedUser(request) {
    const principal = validateAccessToken(config, bearer(request));
    if (!principal.ok) return { principal, user: null };
    const user = await userById(readOne, principal.userId);
    if (!userIsActive(user) || user.role !== principal.role || Number(user.auth_version) !== principal.authVersion) {
      return { principal: { ok: false, code: "forbidden" }, user: null };
    }
    return { principal, user };
  }

  async function requireAuthenticatedUser(request, response) {
    if (!ready) {
      error(response, 401, "unauthorized", "Authentication required.");
      return null;
    }
    const { principal, user } = await authenticatedUser(request);
    if (principal.ok) return user;
    if (principal.code === "forbidden") {
      error(response, 403, "forbidden", "The account is not authorized.");
    } else if (principal.code === "expired") {
      error(response, 401, "access_expired", "The access token has expired.");
    } else {
      error(response, 401, "unauthorized", "Authentication required.");
    }
    return null;
  }

  app.get("/api/auth/session", async (request, response) => {
    const user = await requireAuthenticatedUser(request, response);
    if (!user) return;
    return response.json({ user: publicUser(user) });
  });

  app.post("/api/auth/login", async (request, response) => {
    if (!ready) return error(response, 503, "service_unavailable", "Authentication is temporarily unavailable.");
    const body = bodyObject(request);
    const username = String(body?.username ?? "").trim();
    const password = String(body?.password ?? "");
    if (!username || !password) return error(response, 400, "invalid_request", "JSON username and password are required.");
    const user = await readOne(`SELECT users.id, users.username, users.password_hash, users.role,
        users.display_name, users.bio, users.website_url, users.github_url, users.x_url,
        users.avatar_media_id, users.is_active, users.auth_version
      FROM users WHERE username = ? LIMIT 1`, [username]);
    let validPassword = false;
    if (user && userIsActive(user)) {
      try { validPassword = await bcrypt.compare(password, user.password_hash); } catch { validPassword = false; }
    }
    if (!validPassword) return error(response, 401, "invalid_credentials", "Invalid username or password.");
    const accessToken = issueAccessToken(config, user);
    const refreshToken = opaqueToken();
    const familyId = randomUUID();
    try {
      await createRefreshToken(write, refreshToken, familyId, user.id, config.refreshTtlSeconds);
    } catch {
      return error(response, 503, "service_unavailable", "Authentication is temporarily unavailable.");
    }
    return response.json({ user: publicUser(user), access_token: accessToken, refresh_token: refreshToken });
  });

  app.post("/api/auth/refresh", async (request, response) => {
    if (!ready) return error(response, 503, "service_unavailable", "Authentication is temporarily unavailable.");
    const body = bodyObject(request);
    const presented = String(body?.refresh_token ?? "").trim();
    const replacement = opaqueToken();
    const rotated = await rotateRefreshToken(withTransaction, presented, replacement, config.refreshTtlSeconds);
    if (!rotated) return error(response, 401, "refresh_invalid", "The refresh token is invalid.");
    return response.json({
      user: publicUser(rotated.user), access_token: issueAccessToken(config, rotated.user), refresh_token: replacement,
    });
  });

  app.post("/api/auth/logout", async (request, response) => {
    const body = bodyObject(request);
    const presented = String(body?.refresh_token ?? "").trim();
    const active = await activeRefreshToken(readOne, presented);
    if (active) {
      await write("UPDATE refresh_tokens SET revoked_at = CURRENT_TIMESTAMP WHERE family_id = ? AND revoked_at = ''", [active.family_id]);
    }
    return response.json({ ok: true });
  });

  return {
    validateAccessToken: token => validateAccessToken(config, token),
    requireAuthenticatedUser,
  };
}
