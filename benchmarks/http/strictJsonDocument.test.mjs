import assert from "node:assert/strict";
import test from "node:test";
import { parseJsonDocument } from "./strictJsonDocument.mjs";

test("native JSON syntax, scalar Unicode and finite values", () => {
  for (const text of ['{"name":"Alice"}', 'null', 'true', '[1,-2.5,1e308]', '{"name":"\\ud83d\\ude80"}', '{"name":"\\\\ud800"}']) {
    assert.deepEqual(parseJsonDocument(Buffer.from(text)), JSON.parse(text));
  }
});
test("rejects malformed syntax and nonrepresentable values anywhere", () => {
  for (const text of ['', '{', '{"name":"\\ud800"}', '{"name":"\\udc00"}', '{"\\ud800":1}',
    '{"name":"\\ud800","name":"valid"}', '{"number":1e999}', '{"number":1e999,"number":0}',
    '["\\ud800"]', '01', 'true false', '\ufeff{}', '{"name":"line\nbreak"}']) {
    assert.throws(() => parseJsonDocument(Buffer.from(text)), SyntaxError, text);
  }
});
test("last duplicate wins and HTTP byte decoding retains replacement behavior", () => {
  assert.deepEqual(parseJsonDocument(Buffer.from('{"name":"first","name":"last"}')), { name: "last" });
  assert.deepEqual(parseJsonDocument(Buffer.from([0x22, 0xff, 0x22])), "\ufffd");
});
