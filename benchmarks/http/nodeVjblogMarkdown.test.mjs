import assert from "node:assert/strict";
import { test } from "node:test";
import { renderCommonMarkGfm, renderVjblogMarkdown } from "./nodeVjblogMarkdown.mjs";

const fixtures = [
  ["ordered lists and trailing blank lines", "# Heading\n\n1. first item\n\n",
    "<h1>Heading</h1>\n<ol>\n<li>first item</li>\n</ol>\n"],
  ["GFM tables", "| A | B |\n|---|---|\n| 1 | 2 |\n",
    "<table>\n<thead>\n<tr>\n<th>A</th>\n<th>B</th>\n</tr>\n</thead>\n<tbody>\n<tr>\n<td>1</td>\n<td>2</td>\n</tr>\n</tbody>\n</table>\n"],
  ["task lists", "- [ ] todo\n- [x] done\n",
    "<ul>\n<li><input type=\"checkbox\" disabled=\"\" /> todo</li>\n<li><input type=\"checkbox\" checked=\"\" disabled=\"\" /> done</li>\n</ul>\n"],
  ["autolinks and strikethrough", "https://example.test/path?q=1\n\n~~strike~~",
    "<p><a href=\"https://example.test/path?q=1\">https://example.test/path?q=1</a></p>\n<p><del>strike</del></p>\n"],
  ["raw HTML omission", "<script>alert(1)</script>\n\n<div>raw</div>",
    "<!-- raw HTML omitted -->\n<!-- raw HTML omitted -->\n"],
  ["Unicode headings and titled images", "## Héllo 世界 😀\n\n![alt](https://example.test/a.png \"title\")\n",
    "<h2>Héllo 世界 😀</h2>\n<p><img src=\"https://example.test/a.png\" alt=\"alt\" title=\"title\" /></p>\n"],
  ["blockquotes and fenced code", "> first\n> second\n\n```js\nconst x = 1\n```\n",
    "<blockquote>\n<p>first\nsecond</p>\n</blockquote>\n<pre><code class=\"language-js\">const x = 1\n</code></pre>\n"],
  ["CRLF and horizontal rules", "a\r\nb\r\n\r\n***\r\n", "<p>a\nb</p>\n<hr />\n"],
];

for (const [name, source, expected] of fixtures) {
  test(`cmark-gfm matches the VJ renderer fixture: ${name}`, () => {
    assert.equal(renderCommonMarkGfm(source), expected);
  });
}

test("VJBlog Markdown pipeline matches the current VJ output contract", () => {
  const source = "## HÉllo World!\n\nA\nB\n\n- [ ] todo\n- [x] done\n\n[external](https://example.test/?a=1&b=2 \"title\")\n\n![alt](https://example.test/a.png \"image\")\n\n[clip](/media/uploads/clip.mp4)\n";
  const expected = "<h2 id=\"hllo-world\">HÉllo World!</h2><p>A<br>\nB</p><ul><li><input type=\"checkbox\" disabled> todo</li><li><input type=\"checkbox\" disabled checked> done</li></ul><p><a href=\"https://example.test/?a=1&amp;amp;b=2\" title=\"title\" target=\"_blank\" rel=\"noreferrer\">external</a></p><p><img src=\"https://example.test/a.png\" alt=\"alt\" title=\"image\" loading=\"lazy\" decoding=\"async\" referrerpolicy=\"no-referrer\"></p><p><video controls preload=\"metadata\" src=\"/media/uploads/clip.mp4\" title=\"clip\"></video></p>";
  assert.equal(renderVjblogMarkdown(source), expected);
});
