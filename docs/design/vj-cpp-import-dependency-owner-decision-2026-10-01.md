# Checked import dependency ownership

<!-- VJ-DOC-SCOPE: scoped-record; reviewed 2026-10-02 -->
> **Applicability:** Scoped design/evidence record. The body retains its own dated status and implementation/workload scope. Accepted semantic rules remain subject to explicit decision authority; proposals, test counts, and measurements do not establish current whole-product acceptance or authorize queue execution.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

Status: implemented; scoped review, five builds, 30 ordinary fixtures, and five final comparisons passed response qualification. No stable startup gain is established.

## Attribution

Three ordinary C++ typed-source VJBlog processes each collect dependencies
103 times during recursive module support and the outer worklist. The combined
collection time is 11.763 ms across three processes (3.921 ms per process).
The enclosing imported-function phase is approximately 14 ms. These are
instrumented inclusive intervals; they are not performance gains.

## Root cause and decision

Non-module imported symbols are already bound to a defining module by complete
semantic checking, but dependency collection calls `module_loader_load` again.
It then independently collects imported functions and loads their owners a
second time, although the non-module symbol pass already includes functions.

Use `module_loader_resolve_imported_symbol_owner`, the existing non-module
semantic owner resolver, which validates and reads
bound graph identity. Remove the redundant function-owner pass. Keep namespace
imports, all non-module imports, deterministic sorting, duplicate elimination,
module readiness checks, initialization order, and complete static validation.
No cache or executable-path selector is introduced. Source implementation
identity remains owned by the loader's checked implementation map.

This applies the separation illustrated by [Rust HIR definition identities](https://rustc-dev-guide.rust-lang.org/hir.html): resolution selects a definition;
subsequent consumers access that identity through the compiler-owned map.
This does not copy Rust's type or execution model.

## Acceptance

Review the scoped C++ change; build the product; qualify all fixed public-read
responses on ordinary source execution; compare retained before/after products
with diagnostic profiling off. Record five flag-specific final measurements
before using this stage as a five-strategy performance conclusion. The overall
goal remains incomplete until its broader application and lifecycle gates pass.

## Controlled startup result

The final three diagnostic processes reduce mean dependency collection from
3.921 ms to 1.483 ms, with imported-function phase samples falling from
13.675–14.229 ms to 11.572–11.879 ms. These are instrumented attribution only.

Ten alternating before/after ordinary-source pairs, c16 and 10,000 validated
responses per process, do not establish end-to-end startup improvement. Readiness
medians are 80.244 ms before and 80.978 ms after; paired after/before median is
0.99715, with a 95% bootstrap interval of 0.98960–1.01018. The interval crosses
one. The phase reduction must not be reported as an overall performance gain.
The before product has identical diagnostic plumbing, disabled in both products.

The retained change corrects a redundant ownership traversal; it introduces no
alternative execution path. Further performance work must target a larger cost
or improve the attribution of remaining required work. The full semantic/IR
representation replacement remains unimplemented and unmeasured.

[Final five-strategy results and remaining gates](vj-cpp-import-dependency-owner-result-2026-10-01.md).
