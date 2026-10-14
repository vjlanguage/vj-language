# Markdown Runtime Boundary

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: Implemented generic Runtime boundary and initial VJBlog renderer. The
renderer matches the current Node oracle fixture corpus; broad Markdown
conformance and performance remain unmeasured.

## Decision

`std.markdown.renderHtml(source)` is backed by the replacement Runtime's Rust
Markdown owner. It parses with `pulldown-cmark` as an event stream and writes
HTML into one buffered string. The selected profile enables CommonMark,
tables, strikethrough, task lists, and GFM blockquote kinds. It preserves the
parser's distinction between soft and hard line breaks; callers that require
different presentation can transform rendered HTML in their own content
layer.

Raw inline and block HTML is replaced with an omission marker. Link and image
destinations retain relative URLs and the `http`, `https`, `mailto`, and `tel`
schemes; other explicit schemes are cleared after removing whitespace and
control characters for scheme validation. The host API accepts and returns
ordinary VJ strings. It does not expose parser internals or borrow source text
past the call.

VJBlog-specific presentation lives in a VJ content renderer above the generic
boundary. It currently handles more-marker removal, blockquote continuation,
paragraph line-break policy outside blockquotes, list/task-list normalization,
heading IDs, external-link attributes, uploaded media links, lazy image
attributes, and output trimming. This keeps application output rules out of
the generic Markdown API.

## Rationale

The legacy VJBlog Markdown module imports the retired `std.markdown` owner and
a broad compatibility-helper graph with unresolved `std.object` dependencies.
The replacement is independent VJ code, not an adapter back to that graph.

The CommonMark specification separates block structure from inline parsing and
describes an event-stream implementation model. `pulldown-cmark` uses a pull
parser that emits events and supports transformation before rendering. This
lets the Runtime apply raw-HTML and URL policies without materializing a second
document tree. The application layer can then implement VJBlog presentation
without changing generic Markdown semantics.

## Verification

The ordinary `vj run` process test
`ordinary_run_renders_gfm_without_raw_html_or_unsafe_url_schemes` exercises the
standard-library wrapper and Rust host owner. The VJBlog test
`ordinary_run_renders_vjblog_markdown_with_the_node_html_contract` imports the
exported VJ renderer and compares output with the Node fixture. The composed
application test also verifies generated page HTML after database readback.
These checks cover the current fixture corpus; they are not a complete
CommonMark/GFM conformance claim or a performance result.

## Sources

- [pulldown-cmark project and parser design](https://github.com/pulldown-cmark/pulldown-cmark)
- [CommonMark specification](https://spec.commonmark.org/spec/)
