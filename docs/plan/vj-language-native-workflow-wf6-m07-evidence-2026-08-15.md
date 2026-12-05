# WF6-M07 LSP Diagnostic Parity Evidence

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference.

Date: 2026-08-15

Five representative negative controls were sent through the real native
`vjls --stdio` protocol and through the native compiler:

- malformed retry jitter;
- one-child parallel shape;
- non-boolean choose condition;
- invalid map Activity input;
- workflow `try` without a handler.

Result: **5/5** cases were rejected by both paths. The first native-vjls owner
diagnostic message appeared verbatim in the compiler diagnostic stream for
each case, covering both parser-owned and semantic-owned failures. The LSP
sessions completed normally and published one diagnostic per case.

This closes the focused parser/semantic diagnostic parity boundary. It does
not close navigation, incremental recovery, or the final editor/package gates.
