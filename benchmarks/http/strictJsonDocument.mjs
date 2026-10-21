// The application accepts finite JSON numbers and Unicode scalar strings,
// including in fields later overwritten by duplicate names. Validate every
// lexical value before the native parser applies last-member-wins lookup.
export function parseJsonDocument(input) {
  const text = input.toString("utf8");
  const tokens = /"(?:[^"\\]|\\.)*"|-?(?:0|[1-9]\d*)(?:\.\d+)?(?:[eE][+-]?\d+)?|true|false|null|[{}\[\],:]|\s+/gy;
  let offset = 0;
  while (offset < text.length) {
    const match = tokens.exec(text);
    if (!match) throw new SyntaxError("invalid JSON document");
    const token = match[0];
    if (token[0] === '"' && !JSON.parse(token).isWellFormed()) {
      throw new SyntaxError("JSON string is not a Unicode scalar sequence");
    }
    const first = token.charCodeAt(0);
    if ((token[0] === "-" || (first >= 48 && first <= 57)) && !Number.isFinite(Number(token))) {
      throw new SyntaxError("JSON number is not finite");
    }
    offset = tokens.lastIndex;
  }
  return JSON.parse(text);
}
