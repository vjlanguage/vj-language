import { readFile, writeFile } from "node:fs/promises";
import { fileURLToPath } from "node:url";
import path from "node:path";

const clientDir = path.dirname(path.dirname(fileURLToPath(import.meta.url)));
const schemaPath = path.join(clientDir, "api-contract.json");
const outputPath = path.join(clientDir, "src", "api.generated.ts");
const checkOnly = process.argv.includes("--check");
const contract = JSON.parse(await readFile(schemaPath, "utf8"));

if (contract.contract !== "public-read-v1") throw new Error("Unsupported API contract; expected public-read-v1");
const schemas = contract.schemas;
const names = new Set(Object.keys(schemas));

function typeFor(schema) {
  if (schema.$ref) {
    const name = schema.$ref.replace("#/schemas/", "");
    if (!names.has(name)) throw new Error(`Unknown schema reference: ${schema.$ref}`);
    return name;
  }
  if (schema.type === "string") return "string";
  if (schema.type === "number") return "number";
  if (schema.type === "object" && schema.additionalProperties) return `Record<string, ${typeFor(schema.additionalProperties)}>`;
  if (schema.type === "array") return `${typeFor(schema.items)}[]`;
  throw new Error(`Unsupported schema type: ${JSON.stringify(schema)}`);
}

function renderInterface(name, schema) {
  if (schema.type !== "object" || !schema.properties || !Array.isArray(schema.required)) throw new Error(`Invalid object schema: ${name}`);
  const required = new Set(schema.required);
  for (const field of schema.required) if (!Object.hasOwn(schema.properties, field)) throw new Error(`Missing required property: ${name}.${field}`);
  return `export interface ${name} {\n${Object.entries(schema.properties).map(([field, definition]) => `  ${field}${required.has(field) ? "" : "?"}: ${typeFor(definition)};`).join("\n")}\n}`;
}

const generated = `// Generated from api-contract.json. Do not edit.\n\n${Object.entries(schemas).map(([name, schema]) => renderInterface(name, schema)).join("\n\n")}\n`;
let existing = "";
try { existing = await readFile(outputPath, "utf8"); } catch (error) { if (error.code !== "ENOENT") throw error; }
if (checkOnly) {
  if (existing !== generated) throw new Error("Generated API types are stale; run npm run generate:api-types");
} else if (existing !== generated) {
  await writeFile(outputPath, generated);
}
