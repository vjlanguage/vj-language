# VJ libuv HTTP Protocol Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Active B03 contract

**Owner:** VJ network protocol layer

## Dependency decision

VJ owns one C++20 HTTP/1 protocol implementation in
`src/vm/net_http_protocol.cpp`. It does not reuse libhv's bundled
`http_parser 2.9.1`, because that source belongs to the backend scheduled for
removal. It does not use the uWebSockets parser, because that parser is coupled
to the WebSocket/socket framework lifecycle. No new third-party parser is
required for the accepted request-head slice, so there is no additional
license or vendor artifact.

The protocol layer contains no socket, event-loop, VM callback, or libhv type.
Transport supplies bounded byte spans; protocol parsing returns owned C++
values and explicit states. B04/B05 may consume this layer but may not add a
second parser or recover through libhv.

## Request-head state and limits

A `VjHttpRequestHeadParser` has one terminal state machine:

```text
NeedMore -> Complete
NeedMore -> Failed
```

`Complete` and `Failed` do not admit more bytes. A caller that receives body
bytes in the same transport chunk obtains them through `remainder()` and hands
them to the body decoder; the head parser does not become an unbounded body
collector.

The accepted limits are:

- request line: 8 KiB;
- complete request head: 32 KiB;
- header count: 100;
- header name: 256 bytes;
- header value: 8 KiB.

Only CRLF line endings are accepted. Methods and field names use HTTP token
grammar; targets reject spaces and control bytes; HTTP/1.1 requires exactly
one Host field; obsolete folding and control bytes fail closed. Content-Length
must be one exact decimal value, and Content-Length plus Transfer-Encoding is
rejected as conflicting framing. The initial slice recognizes only `chunked`
transfer coding and records keep-alive according to HTTP version and
Connection tokens.

## Serialization

Request-head serialization emits canonical CRLF lines and lower-case field
names from the parsed model. It rejects invalid tokens, control bytes, header
injection, excessive fields, and excessive aggregate output. The emitted head
must parse successfully through the same strict parser before it is returned.

## Body framing

`VjHttpBodyDecoder` consumes the framing decision from a parsed head. Exact
Content-Length and chunked transfer coding share NeedMore/Complete/Failed
states. Decoded bytes remain private until Complete; `finish()` converts an
incomplete stream into an explicit truncation failure. Completion preserves
bytes belonging to the next keep-alive message.

The body limit is 1 MiB, aggregate chunk framing is capped at 64 KiB, trailers
are capped at 8 KiB and 32 fields, and every chunk size is parsed with bounded
hexadecimal conversion. Chunk extensions may not contain control bytes.
Malformed/overflowed sizes, bad data terminators, conflicting framing,
forbidden framing trailers, excessive body/trailer/framing data, and EOF before
completion fail closed and clear partial decoded data.

## Response head

`VjHttpResponseHeadParser` uses the same bounded header/framing parser as the
request path. It accepts HTTP/1.0 and HTTP/1.1 status lines incrementally,
normalizes header names, combines Connection fields with `close` precedence,
and preserves the exact body prefix without inspecting its bytes as header
syntax. HTTP/1.0 chunked framing, conflicting lengths, malformed status/reason
bytes, and all declared line/header limits fail closed.

Informational and 204 responses reject message-body framing. A 304 response is
bodyless while retaining Content-Length representation metadata; constructing
its body decoder completes without allocation or consumption. Canonical
response serialization shares header validation with requests and parses its
own output before returning it.

## Multi-message lifecycle

Request heads, response heads, and body decoders expose explicit reset on the
same state-machine instance. Reset is rejected while input is incomplete; a
Complete or Failed machine clears its model, diagnostics, payload, trailers,
framing counters, and remainder before accepting the next message. Callers copy
the bounded remainder before reset and feed it into the same instance, so fixed
and chunked keep-alive pipelines preserve byte order without hidden parser
recreation.

B03 is closed by the combined request-head, body, response-head, and
multi-message VM/native corpus on macOS and Linux. Transport/server ownership
and request dispatch remain B04 work and are not claimed by this protocol
contract.
