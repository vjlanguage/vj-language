# ARM Linux correctness-oracle deployment layout

The current ARM VJ prerequisite uses immutable source and product mounts. A Node dependency mount cannot create a missing directory inside that read-only source mount. The SDK installation root also contains the application manifests above its `node_modules` directory; mounting that installation root as `node_modules` gives the wrong module layout.

The verification SDK therefore publishes an explicit `nodeModulesRoot`, `nodeBinary`, and `httpSourceViewRoot` in its deployment descriptor. The application source view links the exact 60 immutable benchmark application source files and adds one empty dependency mountpoint. All application bytes and modes remain unchanged. The ARM dependencies are mounted read-only at that existing mountpoint. No Node loader wrapper, VJ execution selector, or compatibility adapter is introduced. No compiler, value model, GC, scheduler, ownership, host-effect, or cancellation behavior changes.

## Disposition and boundaries

This belongs in verification tooling, outside the product runtime and standard library. It supports reproducible backend comparisons and lets an agent reject an invalid deployment before launching an application. Its complexity cost is one small validator and one explicit SDK deployment descriptor. The helper is ARM Linux specific and binds the immutable image, installed module root, source-view file set and hashes, dependency versions, Node binary and the two actually loaded ARM native bindings.

The source view is owned by the existing ARM SDK namespace and has an 8 MiB source budget. Only immutable source files are linked from the shared snapshot. Node packages, native bindings, build tools, caches and runtime data remain architecture specific. The Node SDK owner has a 512 MiB budget inside the 2 GiB toolchain namespace. It is reusable across current qualification commands and must not be mutated while an acquisition owns it.

A missing source, missing mountpoint below a read-only parent, incorrect module-directory level, changed source member, changed dependency version, or changed native binding is a hard pre-launch failure. There is no alternate runtime path or reduced-functionality fallback. The old failed launch remains evidence and was not relabeled. The first successful HTTP pair uses this exact standard package layout.

## Evidence and use

Run the validator before subsequent launches:

```
python3 scripts/lib/verification/linux_arm64_node_oracle_layout.py CONTRACT.json SDK_DEPLOYMENT.json
```

The deployment descriptor and metadata-only positive/negative controls are retained in `docs/plan/evidence/aarch64-linux-node-oracle-sdk-20261026T1/`. The controls reject both the original missing-mountpoint failure and the wrong module-directory level. They do not launch an application. The original successful acquisition producer was not rewritten after execution.
