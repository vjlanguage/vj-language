# C++ Native Expansion: Static Census Results

Status: verified diagnostic evidence on native ARM64 macOS. No new Node comparison or performance improvement is claimed. Rust/Cargo inputs are unchanged.

## Qualification and ownership

Two C++ files add an optional native-instruction categorization observer: `continuation_object_emitter.cpp` and `aot_preparation_profile.hpp`. Central instruction emission assigns every native instruction exactly once. Nested scopes restore the previous category; frame-base pointer reloads override their enclosing category so they remain separately visible. Category bookkeeping follows source scopes and remains present when profiling is disabled; its disabled compile cost has not been measured. No operand, branch, root, frame or runtime boundary is intentionally changed.

Debug build and 62/62 CTest checks passed. One ordinary AOT ReleaseFast product was built from 7,399 authenticated inputs. Ten serial ordinary cold-source application processes each validate 1,000 responses, check normal shutdown and produce a complete catalog. Independent replay validates their exact product directory, file inventory, binary identity, source/dependency hashes, report paths and all categories.

All ten catalogs have 455 functions, 19,469 checked instructions, 444,228 native instructions and 1,848,960 object bytes. Structural counts and object size match the predecessor. This is not byte-for-byte object identity proof or a disabled-performance qualification. Instrumented results are excluded from comparative scores.

## Disjoint generated instruction counts

Counts are identical in all ten processes. They describe generated code, not execution frequency, CPU time or request latency.

| Category | Instructions | Share |
| --- | ---: | ---: |
| frame_base_reload | 98,657 | 22.21% |
| cursor_publication | 95,650 | 21.53% |
| resume_dispatch | 73,417 | 16.53% |
| semantic_control | 68,747 | 15.48% |
| frame_value_access | 35,486 | 7.99% |
| host_callback | 33,240 | 7.48% |
| initialized_flags | 28,276 | 6.37% |
| prologue_epilogue | 7,735 | 1.74% |
| phi_transfer | 3,020 | 0.68% |
| census | 0 | 0.00% |

`frame_base_reload` counts instructions that retrieve an argument-array pointer from its native save area. `frame_value_access` counts load/store address work outside the more specific cursor/flag/phi/callback/census scopes. `resume_dispatch` covers the generated dispatch trees; the cursor reads feeding them retain their frame-access ownership. No category is a disjoint request CPU interval.

## Diagnostic timing

These are measured observer costs, without a matched predecessor/Node cohort. They are not evidence of another improvement. Parent catalog/admission scopes overlap and must not be summed.

| Interval | Median ms | Minimum ms | Maximum ms |
| --- | ---: | ---: | ---: |
| nativeEmissionMs | 16.155417 | 15.856042 | 31.078416 |
| catalogTotalMs | 26.365291 | 25.114750 | 45.693292 |

## Review corrections and evidence limits

The launched producer lacked an exact generation-root/member-set assertion. Its exact source is retained as `acquire_diagnostics-launched.py`. The review arrived after all ten processes were terminal. The strengthened producer and independent replay authenticate the actual current root and full member set; no prior product is admitted. The review timing and resolution remain explicit in `guard-review-resolution.json`. Three substituted-root/member fixtures and five malformed category fixtures were rejected. The independent verifier also explicitly rejects optimized Python; otherwise bare assertions could be stripped. Normal replay and the optimized-mode rejection are retained.

The AOT observer product archive retains 25 exact files, modes and hashes. This generation does not requalify all five policies or change the previous five-policy scores. Complete application parity, startup CPU, peak RSS, warm artifacts and platform coverage remain open. Debug was executed on the actual host with deployment-target/library-version warnings; it is not older-macOS compatibility proof.

## Selected next component

The repeated stable-pointer reload is a confirmed source of native expansion. [Frame-base register binding](vj-cpp-frame-base-binding-decision-2026-10-03.md) is the next selected implementation: five callee-saved pointers, preserving canonical storage, external ABI and all existing root/cursor/failure boundaries. The static count is an opportunity bound, not an expected 22.21% startup or throughput gain. Save/restore cost and unbound bases must be included in the implementation comparison.

Cursor publication and resume dispatch are also substantial generated categories, but changing them requires a separate position/root/recovery contract. Their static size does not prove they dominate runtime CPU.

[Raw evidence, reproduction and archived observer product](../plan/evidence/cpp-native-expansion-census-2026-10-03/README.md) (unavailable). [Last scored five-policy generation](vj-cpp-emitter-binding-five-policy-results-2026-10-03.md).
