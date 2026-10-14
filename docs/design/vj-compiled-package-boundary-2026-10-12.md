# VJ Compiled Package Boundary

## Decision

VJ will execute published compiled packages. A package is the unit of
semantic ownership, invalidation, linking, and runtime loading. Individual
source modules are compiler inputs, not runtime owners.

The current interface-pack promotion path is retired by this design. An
interface-only record may describe a dependency during compilation, but it
must never be promoted back to a source module on the ordinary run path.

## Why the current boundary is wrong

The existing semantic pack stores declarations and types, while executable
bodies remain in source files. `vj run` therefore authenticates metadata,
reopens source modules, creates analyzers, and reconstructs the checked graph
before lowering. The aggregate file is currently only fingerprinted; it is not
the owner used by the checked graph or the runtime. This recreates the same
work on every process and makes the package boundary non-authoritative.

The root fix is to move ownership from source modules to a body-complete
compiled package. Adding more call fast paths or caching individual type
lookups cannot remove this work.

## Package format

Each published package contains one authenticated manifest and one executable
image:

1. package identity and dependency identities;
2. compiler producer, language, target, ABI, and runtime fingerprints;
3. source and manifest content hashes for invalidation;
4. a deep export index for direct importers, with lazy decoding of unused
   declarations;
5. checked type/layout metadata and declaration ownership;
6. checked executable bodies and initialization records;
7. relocation/link information for the selected runtime image;
8. a signature or content hash covering the complete package.

The package is accepted only when all fingerprints and dependency identities
match the current compiler and runtime. A missing, stale, or body-incomplete
package is rejected and rebuilt through the canonical compiler; it is never
silently treated as a valid execution owner.

## Compilation model

The compiler operates on one package graph:

```
source files -> parse once -> resolve one package graph -> check once
             -> lower once -> publish package image
```

Imported declarations are read from the dependency package export index. The
compiler does not create a second analyzer for every imported package during
the same admission. Function bodies of the current package are checked once,
then written into the image. Generic bodies and inline candidates are stored
in the package metadata when downstream specialization requires them.

The standard library and intrinsic facilities are shipped as compiler-owned
packages with checked bodies. Their host contracts, type layouts, and ABI
identities are part of the package fingerprint. They are loaded as executable
owners, not parsed as ordinary application source on every run.

## Runtime loading

`vj run app.vj` uses this order:

1. resolve the application package identity;
2. validate the package manifest and dependency closure;
3. map the executable image and export index;
4. construct one runtime execution graph from package-owned functions;
5. compile lazily only functions that are actually reached.

If no valid application package exists, the launcher performs one canonical
source compilation and publishes the package before execution. That source
cold path is measured separately from artifact startup. It must not re-enter
source loading for already published standard-library or dependency packages.

## Five execution tiers

The five existing performance strategies become policies over the same package
and function identity, not five independent module backends:

1. baseline checked interpreter;
2. quick native lowering;
3. optimized native lowering;
4. profile-guided optimized lowering;
5. persisted native image reuse.

All tiers consume the same checked function body, value layout, ownership,
exception, and async contracts. Promotion changes execution policy only; it
does not rebuild or re-admit the package graph.

## Replacement order

1. Define and authenticate the body-complete package manifest and image.
2. Publish the standard library and intrinsic packages through that format.
3. Make checked graph admission consume package owners without source
   promotion.
4. Make the ordinary product launcher load the package closure and select the
   five execution tiers from one image.
5. Delete the source-promotion and interface-only execution branches after
   the semantic and VJ Blog/Express correctness gates pass.
6. Re-run source-cold, artifact-start, and steady-state benchmarks only after
   the replacement path is the sole ordinary product path.

## Mature implementation principles used

- Go publishes export data and object code per package, so downstream
  compilation does not reopen every transitive dependency.
- Rust crates publish metadata together with compiled artifacts and identify
  them by compiler and target compatibility.
- V8 uses serialized code caches and snapshots so built-ins and previously
  compiled code are materialized instead of rebuilt in every isolate.

VJ adopts the ownership boundary behind these mechanisms, while retaining its
own checked semantics and runtime contracts. The goal is not to copy a cache
format; it is to make a validated compiled package the only ordinary execution
owner.

## Acceptance gates

The replacement is not complete until:

- a package with an invalid dependency or body fingerprint is rejected;
- a valid package run performs no source promotion for packaged dependencies;
- VJ Blog and VJ Express pass their full correctness gates through the package
  loader;
- the five tiers use one package identity and produce equivalent results;
- source-cold, artifact-start, and steady-state measurements are recorded with
  the fixed Node.js comparison workload.
