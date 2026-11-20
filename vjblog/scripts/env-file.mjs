import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { TextDecoder } from "node:util";

// Sticky matching supplies the current-position anchor; a `^` anchor would
// incorrectly reject keys after an `export ` prefix.
const KEY = /[A-Za-z_][A-Za-z0-9_]*/y;

// This parser intentionally mirrors scripts/env/env_file.py and
// include/vj/runtime/env_file.hpp. Node's process.loadEnvFile accepts a
// different superset (including malformed quoted assignments), so using it
// here would make host-language configuration semantics diverge.
export function parseEnvFile(input) {
  if (input.includes("\0")) throw new Error("environment file contains NUL");
  let text = input.replace(/^\uFEFF/, "").replaceAll("\r\n", "\n");
  if (text.includes("\r")) throw new Error("environment file contains a lone carriage return");
  // Environment keys are identifiers but may still be names with special
  // Object prototype behavior (for example `__proto__`). Use a data-only map
  // so every accepted key remains an ordinary parsed value.
  const values = Object.create(null);
  let at = 0;
  const line = () => text.slice(0, at).split("\n").length;
  const invalid = () => { throw new Error(`invalid environment assignment at line ${line()}`); };
  const horizontal = () => { while (at < text.length && (text[at] === " " || text[at] === "\t")) at += 1; };
  while (at < text.length) {
    horizontal();
    if (at === text.length) break;
    if (text[at] === "\n") { at += 1; continue; }
    if (text[at] === "#") { const end = text.indexOf("\n", at); at = end < 0 ? text.length : end; continue; }
    if (text.startsWith("export ", at)) {
      let candidate = at + 7;
      while (candidate < text.length && (text[candidate] === " " || text[candidate] === "\t")) candidate += 1;
      KEY.lastIndex = candidate;
      if (KEY.exec(text)?.index === candidate) at = candidate;
    }
    KEY.lastIndex = at;
    const match = KEY.exec(text);
    if (!match || match.index !== at) invalid();
    const key = match[0];
    at += key.length;
    horizontal();
    if (at >= text.length || text[at] !== "=") invalid();
    at += 1;
    const valueStart = at;
    horizontal();
    if (at > valueStart && (at === text.length || text[at] === "\n" || text[at] === "#")) invalid();
    let value;
    if (at < text.length && (text[at] === "'" || text[at] === '"')) {
      const quote = text[at++];
      const end = text.indexOf(quote, at);
      if (end < 0) invalid();
      value = text.slice(at, end);
      if (quote === '"') value = value.replaceAll("\\n", "\n");
      at = end + 1;
      horizontal();
      if (at < text.length && text[at] !== "\n" && text[at] !== "#") invalid();
    } else {
      const begin = at;
      while (at < text.length && text[at] !== "\n" && text[at] !== "#") at += 1;
      value = text.slice(begin, at).replace(/[ \t]+$/, "");
    }
    values[key] = value;
  }
  return values;
}

// Defaults are installed before configuration is read; process values win.
export function loadEnvFile(file) {
  const bytes = readFileSync(file);
  let text;
  try {
    text = new TextDecoder("utf-8", { fatal: true }).decode(bytes);
  } catch (error) {
    if (error instanceof TypeError) {
      throw new Error("environment file is not valid UTF-8", { cause: error });
    }
    throw error;
  }
  const values = parseEnvFile(text);
  for (const [key, value] of Object.entries(values)) {
    if (!Object.hasOwn(process.env, key)) process.env[key] = value;
  }
}

// Preserve the distinction between an absent key and an explicitly empty value.
export function lookupEnv(name, environment = process.env) {
  return Object.hasOwn(environment, name) ? environment[name] : undefined;
}

export function requireEnv(name, environment = process.env) {
  const value = lookupEnv(name, environment);
  if (value === undefined) throw new Error(`required environment variable is not set: ${name}`);
  return value;
}

export function loadPackageEnv(packageRoot) {
  const explicit = process.env.VJ_ENV_FILE;
  const file = explicit !== undefined ? resolve(explicit) : resolve(packageRoot, ".env");
  try {
    loadEnvFile(file);
  } catch (error) {
    if (explicit === undefined && error.code === "ENOENT") return;
    throw new Error(`Environment file could not be loaded: ${file}: ${error.message}`, { cause: error });
  }
}
