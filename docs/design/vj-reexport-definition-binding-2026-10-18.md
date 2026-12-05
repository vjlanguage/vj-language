# Re-exported function definition ownership

A public function re-export resolves to the defining declaration and its checked type context. The public facade remains the ordered static initialization root. Renames, forwarding facades, and overloads preserve the defining function identity; private overloads remain inaccessible. Missing static application re-export owners reject during package discovery, before execution effects.

`PackageCompilationSession::index_reexports` indexes exports against the admitted static module graph. Semantic-pack restoration retains authenticated origin paths and exported declarations. Qualified member and scope-access lookup use the checked export binding and its defining overload candidates; they do not synthesize facade functions.

The maintained end-to-end checker is [`reexport_definition_binding_test.py`](../../engine/cpp/tests/reexport_definition_binding_test.py). It covers named, renamed, transitive, initialization-effect, overloaded, reserved-module, local named-export, and private-overload cases through source, checked-provider, program, and AOT lanes. It verifies authenticated artifact loading without source recompilation, and rejects an uncalled invalid re-export body before effects. Evidence scope is semantic and ownership correctness, not performance or complete package acceptance.

Implementation owners: [`package_compilation.cpp`](../../src/module/package_compilation.cpp), [`module_semantic_pack.cpp`](../../src/module/module_semantic_pack.cpp), and [`checked_source_program.hpp`](../../engine/cpp/include/vj/checked_source_program.hpp). The prior migration chronology and raw acquisitions are not retained as current guidance; this page states the verified owner boundary and maintained probe.
