// @vitest-environment jsdom
import { Children, isValidElement, type ReactElement, type ReactNode } from "react";
import { expect, test } from "vitest";
import { highlightCode, loadHighlighter } from "../src/lib/highlighter";

function lineText(line: ReactNode): string {
  return Children.toArray(line)
    .map((token) => isValidElement(token)
      ? String((token as ReactElement<{ children?: ReactNode }>).props.children ?? "")
      : String(token ?? ""))
    .join("");
}

test("loads a common language alias and preserves highlighted source text", async () => {
  const lines = await highlightCode("const title = 'VJ Blog'", "ts");

  expect(lines).toHaveLength(1);
  expect(lineText(lines?.[0])).toBe("const title = 'VJ Blog'");
});

test("returns no highlighted lines for an unsupported language", async () => {
  await expect(highlightCode("plain text", "not-a-supported-language")).resolves.toBeNull();
});

test("preserves source lines when highlighting multiline code", async () => {
  const lines = await highlightCode("const first = 1;\nconst second = 2;", "typescript");

  expect(lines).toHaveLength(2);
  expect(lines?.map(lineText)).toEqual(["const first = 1;", "const second = 2;"]);
});

test("tokenizes ANSI output line by line without dropping text", async () => {
  const highlighter = await loadHighlighter("ansi");
  expect(highlighter).not.toBeNull();
  const result = highlighter!.highlight("first log line\nsecond log line");

  expect(result.lines).toHaveLength(2);
  expect(result.lines.map(lineText)).toEqual(["first log line", "second log line"]);
});

test("loads every language registered by the code highlighter", async () => {
  const languages = [
    "bash", "css", "diff", "html", "javascript", "json", "jsx", "markdown",
    "python", "sql", "tsx", "typescript", "yaml",
  ];

  for (const language of languages) {
    const highlighter = await loadHighlighter(language);
    expect(highlighter, `${language} should be registered`).not.toBeNull();
    expect(highlighter!.highlight("sample").lines).toHaveLength(1);
  }
});

test.each([
  ["js", "javascript"], ["md", "markdown"], ["py", "python"], ["sh", "bash"],
  ["shell", "bash"], ["shellscript", "bash"], ["ts", "typescript"],
  ["yml", "yaml"], ["zsh", "bash"],
])("resolves the %s language alias", async (alias, language) => {
  const highlighter = await loadHighlighter(alias);
  expect(highlighter).not.toBeNull();
  expect(highlighter!.highlight("sample").lines).toHaveLength(1);
  expect(await loadHighlighter(language)).not.toBeNull();
});
