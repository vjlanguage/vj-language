# C++ Ordinary Program Artifacts

## Status and scope

Native ordinary artifact correctness is qualified for the fixed cases below; current-generation comparative performance remains unqualified. This replaces legacy bytecode generation only in explicitly selected C++ product builds. The default product, REPL and debugger are not yet qualified as replacement entry points. Rust is unchanged. Standard-library redesign is outside this task.

## Ownership and execution boundary

The frontend completely validates the entry point's transitive static-import graph, including uncalled function bodies, before effects. Checked lowering publishes an immutable program generation. The frontend is destroyed before serialization. Compilation does not execute main.

The engine owns encoding, publication, decoding and admission. The CLI includes only the opaque program interface in cpp_product_runner.h. Importing checked runtime implementation headers into the legacy CLI exposed incompatible VjValue representations and failed compilation; separating their owning translation units fixes that boundary without changing either value representation.

The decoder publishes the same immutable checked program owner used by source execution. Each execution creates a fresh runtime instance through the ordinary product runner, with the selected strategy, shutdown behavior and SQLite policy. Runtime handles, AST pointers and mutable instance state are never serialized.

## File contract

The format uses an 88-byte little-endian header followed by the original entry path and checked program tables. It contains VJCP magic, version 1, zero reserved flags, path and payload lengths, a 32-byte producer digest and a 32-byte content digest. The content digest covers header bytes 0 through 55 and all bytes after the header. The producer identity is the SHA-256 digest of the complete producing executable.

The decoder rejects unsupported versions, flags, section bounds, trailing bytes, producer mismatches, digest mismatches, embedded NUL paths and invalid checked tables. Admission validates complete function bodies and the product entry contract before execution. Default payload and path bounds are 128 MiB and 16 KiB respectively.

POSIX publication stages a unique file beside the destination, writes all bytes, synchronizes and closes that file, then atomically renames it. Failed compilation or staging must preserve the previous destination. Directory durability across power loss is not qualified. Windows publication is explicitly unsupported at this stage.

## Ordinary CLI paths

Selected C++ builds accept one source root, the host target and program emission. Their default output is a.vjp. Explicit and configuration-selected output names may omit the suffix. Ordinary run identifies those files by bounded VJCP magic before project-script lookup; complete validation belongs to the reader. A .vjp suffix requires artifact admission and cannot fall back to source parsing after rejection.

Build --run reads the published artifact using the ordinary loader. It does not execute the compiler's in-memory generation directly. Application arguments remain owned by the original script path and actual user argument tokens.

Legacy preparation, bytecode emission, watch and workflow run modes reject before script resolution or application effects in selected C++ products. Native executable/object output, cross-target builds, debugger metadata and multi-root compilation remain unsupported in this integration stage.

## Product disposition

The artifact belongs in the compiler/runtime core: it allows backend services and automation programs to execute an already checked generation independently of their source files. A single admission and execution owner improves agent verification and repair. Its cost is an explicit versioned binary contract, validation code and producer compatibility policy. It is not an automatic source cache; graph invalidation and portable compatibility require separate design and acceptance.

## Acceptance evidence

The initial generation was cancelled for review corrections. Retry 1 passed frontend tests but failed ordinary product compilation because of the value-header boundary collision. Both generations retain their provenance and failures. Retries 2 and 3 were stopped under controlled driver termination for error-boundary corrections. Retry 4 includes opaque engine I/O, pre-script dispatch checks, allocation exception containment and safe empty diagnostics; its results require independent authentication before acceptance.

Required checks include frontend codec corruption coverage, fresh product build identity, ordinary source regressions, artifact build/run, source and imports removed after build, extensionless names colliding with project scripts, unsupported modes without effects, corrupted files, invalid-source overwrite preservation, build-and-run, and representative read and persistent-write application workloads. Those correctness checks do not establish a new performance ratio. Fresh cold-source and explicit-artifact measurements must remain separate in the five-strategy Node.js comparison.


## Qualified Native integration

`../plan/evidence/cpp-ordinary-program-artifact-retry-5-2026-10-05/README.md` records independently authenticated final-source acceptance: frontend regressions, fresh Native ordinary product, 12 source cases, five artifact build/run cases, source-removal execution, extensionless project-script collision, negative modes and damaged artifacts, invalid-source destination preservation, build-and-run, and 420 validated application responses across ordinary source and explicit-artifact paths. Persistent edits have independent final database checks. Rust identities remain unchanged. Earlier generations and verifier failures remain retained. This evidence does not qualify the other four artifact strategies or new comparative performance ratios.


## Five-product fixed correctness gates

`../plan/evidence/cpp-five-ordinary-artifact-products-retry-1-2026-10-05/README.md` independently qualifies all five explicit C++ flags: 60 ordinary source cases, 25 artifact build/run cases and 2,100 response-body/header/lifecycle-validated application requests, with independent final SQLite checks. Exact command sets, work directories, artifact source paths, producer/content hashes, source/external inputs and runtime package identities are bound. AOT retains its successful original build after a pre-execution disk refusal and reacquires 42 runtime commands; that origin and refusal are independently checked. The controlled verifier SIGTERM case passes. The other product/tool/default/performance limits above remain open.
