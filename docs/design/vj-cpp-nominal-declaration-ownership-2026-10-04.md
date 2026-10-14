# Nominal declaration ownership at the C++ source boundary

Status: provenance implemented; components pass, product qualification is partial.
See [current results](vj-cpp-nominal-declaration-ownership-results-2026-10-04.md).

## Confirmed missing boundary

Semantic record types retain a source path and byte offset but no canonical
`ASTDecl` owner. Substitution and instantiation copy those descriptive locations.
They cannot distinguish two retained checked snapshots of the same path and
position. A session nominal token must therefore originate from an admitted
canonical declaration, not from an equal name, field layout or location.

## Selected mechanism

Retain a borrowed canonical declaration pointer on semantic record types. All
local, imported, substituted and instantiated records preserve that owner. Enum
payload records captured by the executable type graph retain the parent enum
owner and an explicit alternative index. The frontend compilation owner retains
those AST arenas throughout admission; this pointer is not a serialized identity
or an independently owned source snapshot.

`CheckedCompilationGraph` indexes canonical declarations in each fully checked
admitted module, including exported declarations and inline-module children. Source graph capture optionally returns one nominal
origin per captured node, including synthetic enum payload records. Ordinary
`lower_admitted_graph` authenticates all nominal origins against that checked
module graph before aggregate layouts, literals or executable bodies are bound.
It verifies declaration kind, name, module, position, the exact canonical enum descriptor, and enum payload ownership;
the descriptor's location alone is insufficient. Existing low-level graph fixtures
remain capture-only evidence, not an alternative ordinary product admission path.

This closes the provenance boundary required by later session token issuance.
Stable generic instantiation tokens, frozen frontend candidates and binding those
tokens into `SessionTypeCatalogue` remain separate implementation work. The change
must not be described as complete incremental frontend or product cutover.

## Mature implementation comparison

[Go's named type representation](https://github.com/golang/go/blob/master/src/go/types/named.go)
retains its defining type-name object and generic origin rather than identifying a
named type by display text. VJ applies this ownership principle to its checked
source declaration. Go's type and generic semantics are not copied. Retained VJ
snapshots will additionally need session-issued declaration identities before
source owners can be retired or serialized.

## Failure and acceptance

Declaration ownership is assigned once and cannot be rebound to another owner.
Generic copies preserve it. A missing, foreign or mismatched declaration causes
ordinary source lowering to fail before runtime effects. Enum tuple/record payload
origins must identify an actual alternative of the admitted parent enum.

Check local/imported record and enum provenance, generic substitution and
instantiation, equal descriptive locations with foreign declaration ownership,
synthetic payload origins, and the ordinary C++ product path. Preserve rejected
captures and version each successful evidence acquisition. Current application
performance remains unknown until ordinary equivalent workload measurements.

Backend/automation benefit: unambiguous source ownership for retained checked
metadata. Agent benefit: declaration identity and display metadata have explicit
separate contracts. Placement: semantic/compiler infrastructure. Complexity cost:
one borrowed pointer per semantic record and one declaration index per checked
graph. Rust and standard-library redesign are outside this change.
