# VJ Language Charter

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Status:** Frozen for the VJ language-foundation work  
**Owner:** VJ Language Platform

## 1. Identity

VJ is a simple, gradual, general-purpose programming language for building
real products. Its intended product range includes servers, games, tools,
desktop applications, and other native or runtime-backed software. Server
development is an important use case, but VJ is not a Web-first language.

VJ is built on a maintained C++ language/runtime foundation, supports a managed
runtime by default, and provides native compilation where product performance,
deployment, or integration requires it.

## 2. Primary users

VJ is for developers who want to:

- start with a small amount of ceremony;
- add type information progressively as a codebase grows;
- build an executable product rather than only a script or prototype;
- use the same language across application logic, tools, and native boundaries;
- choose between convenient managed execution and native product delivery;
- keep the language model understandable without adopting every advanced type
  or memory feature from systems languages.

## 3. Priority order

When language goals conflict, VJ uses this order:

1. **Semantic coherence and product correctness** — the same source construct
   must mean the same thing across compiler phases, VM, native execution, and
   supported tools.
2. **Simplicity and learnability** — prefer fewer concepts with clear rules
   over overlapping feature families or clever implicit behavior.
3. **Gradual typing** — allow useful code to start lightly typed and become more
   precise without reopening unsound implicit dynamic conversions.
4. **Runtime safety and resource predictability** — GC is the default memory
   model, but external resources, native handles, failures, and shutdown must
   have explicit contracts.
5. **Native performance and deployment** — native compilation, predictable
   resource use, and FFI are product capabilities, but never justify VM/native
   semantic divergence.
6. **Iteration speed and developer experience** — diagnostics, formatter,
   editor support, testing, debugging, and profiling must make the safe path
   practical.
7. **Domain breadth** — support several product categories through stable
   foundations and libraries, not by adding one-off language syntax for every
   domain.

## 4. Core design commitments

### Simple

The core language should be teachable as one coherent model. New syntax or a
new type-system rule requires a demonstrated product problem, a complexity
cost, and an explanation of why an existing construct is insufficient.

### Gradual

Unannotated code is a valid starting point. Typed code gains compile-time
guarantees and better tooling. Dynamic boundaries remain explicit: convenience
must not silently turn an `any`, open object, or external value into an
unverified concrete type.

### Managed by default, native when needed

VJ uses GC rather than pursuing Rust-equivalent borrow checking in this charter.
That choice reduces entry cost and supports closures and dynamic values. It
does not remove the need for deterministic cleanup of files, sockets, locks,
native handles, graphics resources, and external processes.

### One language, two execution paths

VM and native execution are implementation paths for the same language. A
feature is not product-complete when it only works in one path or has a
different observable meaning in the other path.

### Libraries before domain syntax

Servers, games, tools, and desktop applications should first be supported by
values, collections, modules, errors, resources, FFI, concurrency/runtime
primitives, and tooling. Domain-specific syntax is justified only when a
library/API contract cannot provide the required clarity or safety.

## 5. Deliberate non-goals for this foundation

VJ does not attempt to be:

- a Web-only or Promise-oriented language;
- a Rust replacement with a borrow checker and ownership inference;
- a complete copy of Go's concurrency model;
- a TypeScript compatibility layer;
- a language-feature catalogue covering every advanced type-system technique;
- a separate workflow or Canvas language.

Future async, task, collection, metaprogramming, or ownership features must be
evaluated against this charter and enter through a bounded owner task. Their
absence from the current language is not permission for documentation or tools
to present them as implemented.

## 6. Acceptance test for future language work

A proposed core-language feature belongs in VJ only if it can answer all of the
following:

1. Which VJ product problem does it solve?
2. Why can the problem not be solved by an existing language/library/runtime
   contract?
3. What new concept, syntax, implicit rule, or maintenance cost does it add?
4. How does it behave in VM, native, FFI, diagnostics, formatter, and editor
   paths?
5. How does it help at least one of the server, game, tool, or desktop product
   categories without making the common core harder to learn?

If these answers are not evidence-backed, the feature remains deferred rather
than being added as speculative language surface.

## 7. Product bar authority

Operational must / staged / must-not decisions for the Language Platform, and
the mandatory five-question selection gate, are owned by
[`vj-language-product-bar-2026-08-02.md`](vj-language-product-bar-2026-08-02.md).
That document is a decision gate used together with the foundation change gate
and LT-042 proposals. It does not replace this charter's identity or priority
order.
