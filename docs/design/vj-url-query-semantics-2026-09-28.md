# URL Query Semantics

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Date: 2026-09-28
Status: Query parsing and dynamic path-segment decoding are implemented and covered through ordinary `vj run`; URL construction remains unimplemented
Scope: Parsing raw HTTP query strings for standard-library and application code

## Decision

`std.http.Request.query` retains the raw query string without its leading
question mark. URL decoding belongs to `std.url`, not the HTTP transport or a
framework request object. `std.url.parseQuery` returns an ordered array of
`QueryParameter { name, value }` records. Duplicate names remain separate and
in source order. `getAll` returns every matching value; `first` returns the
first matching value and returns an empty string when absent. Callers use
`getAll` when they must distinguish absence from a present empty value.

The parser uses the `application/x-www-form-urlencoded` query rules:

- `+` decodes to a space;
- valid percent-encoded bytes are decoded as UTF-8;
- invalid UTF-8 is replaced with U+FFFD;
- malformed percent escapes remain literal text;
- a query may be supplied with or without a leading `?`.

The parser does not invent nested objects for bracketed names. For example,
`filter[tag]=rust` yields the string key `filter[tag]`. This matches a simple
query parser's preservation of names and duplicate values; application code
must define any higher-level schema.

## Mature implementation comparison

Node's `URLSearchParams` preserves query entries in order, exposes all values
for a repeated name, and returns the first value from `get`. Go's
`url.ParseQuery` groups values by key and preserves each key's value order.
VJ uses an ordered pair array because it preserves both global entry order and
duplicates without imposing a map policy. The small public helpers provide
the common first/all lookup operations.

The Rust `form_urlencoded` parser supplies form-query decoding and yields a
sequence of decoded name/value pairs. VJ keeps URL policy in a typed source
module while the host adapter owns only byte-level decoding. This avoids
embedding parsing in HTTP request construction and leaves business modules
with a reusable, testable representation.

## Ownership and failure behavior

The transport owns the raw request-target parse and passes a UTF-8 query string
to VJ. `intrinsic.url` converts it into an owned `[[string]]` value. The
`std.url` wrapper checks each pair's two-element shape and constructs typed
records. Query parsing performs no filesystem, environment, or network access.
The HTTP runtime currently limits request-body size but has no separately
selected request-target/query-size limit. A production route migration must
close that transport boundary with an explicit request-target limit and a
defined rejection response; the parser does not silently truncate input.

Path-segment decoding is a separate router concern. `std.url.decodePathSegment`
decodes percent-encoded bytes as UTF-8, preserves literal `+`, and rejects
malformed escapes or invalid UTF-8. `std.httpRouter` decodes matched dynamic
segments before invoking handlers and returns 400 for a malformed parameter.
Encoded slashes decode inside the captured parameter; they do not change route
matching because matching occurs against raw path segments. Express exposes
named route captures in `req.params` after URI decoding. The process test covers
successful decoding and the 400 status, but does not claim byte-for-byte
equivalence of Express's error body or headers.

## Verification

An ordinary process test exercises `vj run` and checks a leading `?`, ordered
duplicates, `+`, percent-encoded non-ASCII UTF-8, empty and valueless entries,
malformed percent escapes, invalid UTF-8, and absent names. The test verifies
the source API through its host ABI; it is not an application performance
measurement.

## Sources

- [Node.js URL and URLSearchParams API](https://nodejs.org/api/url.html)
- [Go `net/url` package](https://pkg.go.dev/net/url)
- [Rust `form_urlencoded::parse`](https://docs.rs/form_urlencoded/latest/form_urlencoded/fn.parse.html)
- [Express routing and route parameters](https://expressjs.com/en/guide/routing/)
