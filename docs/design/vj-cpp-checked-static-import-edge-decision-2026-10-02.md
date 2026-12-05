# Checked static import edges

`SemanticAnalyzer::checked_module_edges` records import declarations and their
canonical owners for the analyzed program. `CheckedCompilationGraph::admit`
requires a completely checked source owner, rejects duplicate or detached edges,
validates body-complete dependency owners, and constructs graph edges from those
records. It does not re-resolve import paths while assembling the admitted graph.

See [`SemanticAnalyzer`](../../include/vj/semantic_analyzer.hpp),
[`CheckedCompilationGraph`](../../include/vj/checked_compilation_graph.hpp), and
the [checked module graph fixtures](../../tests/ir/test_cpp_checked_type_graph.cpp).
The edge table is scoped to its analyzer/program generation. It does not replace
package resolution, admit interface-only dependencies, or establish performance
or whole-language acceptance.
