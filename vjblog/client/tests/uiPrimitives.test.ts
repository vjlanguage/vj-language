import { readdirSync, readFileSync } from "node:fs";
import { join, sep } from "node:path";
import { fileURLToPath } from "node:url";
import ts from "typescript";
import { expect, test } from "vitest";

const source = fileURLToPath(new URL("../src/", import.meta.url));
const officialComponents = join("components", "ui") + sep;
const controls = new Set([
  "button", "input", "textarea", "select", "option", "optgroup",
  "label", "fieldset", "legend", "details", "summary", "dialog", "progress",
  "table", "caption", "thead", "tbody", "tfoot", "tr", "th", "td",
]);

test("application controls use the generated shadcn components", () => {
  const violations: string[] = [];
  for (const file of readdirSync(source, { recursive: true, encoding: "utf8" })) {
    if (!file.endsWith(".tsx") || file.startsWith(officialComponents)) continue;
    const ast = ts.createSourceFile(file, readFileSync(join(source, file), "utf8"), ts.ScriptTarget.Latest);
    function visit(node: ts.Node) {
      if (ts.isCallExpression(node) && ts.isPropertyAccessExpression(node.expression)
        && ts.isIdentifier(node.expression.expression) && node.expression.expression.text === "window"
        && ["alert", "confirm", "prompt"].includes(node.expression.name.text)) {
        const line = ast.getLineAndCharacterOfPosition(node.getStart(ast)).line + 1;
        violations.push(`${file}:${line}: window.${node.expression.name.text}`);
      }
      if ((ts.isJsxOpeningElement(node) || ts.isJsxSelfClosingElement(node)) && ts.isIdentifier(node.tagName)
        && controls.has(node.tagName.text)) {
        const line = ast.getLineAndCharacterOfPosition(node.getStart(ast)).line + 1;
        violations.push(`${file}:${line}: <${node.tagName.text}>`);
      }
      ts.forEachChild(node, visit);
    }
    visit(ast);
  }
  expect(violations).toEqual([]);
});
