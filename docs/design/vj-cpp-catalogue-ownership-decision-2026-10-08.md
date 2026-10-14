# C++ declaration catalogue ownership redesign

Status: source-audited proposal; implementation and performance acceptance pending.

## Problem and evidence

Ordinary native-baseline admission computes 455 complete declared-table hashes even though its bootstrap has no external strategy catalogue owner. A subsequent buffer change did not remove the added preparation cost: 8.253417 ms versus 2.097916 ms in an unscored diagnostic pair. The ten-round scored comparison still reports paired startup 1.11976 relative to the predecessor. Evidence: `../plan/evidence/cpp-buffered-identity-startup-diagnosis-20261008T033755Z/` and `../plan/evidence/cpp-buffered-identity-small-read-score-20261008T033421Z/`.

The current independent strategy catalogue copies declaration tables and calculates matching hashes again. Hashes prevent incorrect binding under that API, but the API itself creates the duplicated identity problem. Removing authentication or adding a native-only skip would leave the ownership design unresolved.

## Mature mechanism and tradeoffs

LLVMContext owns common identity state and prevents arbitrary intermixing of objects from different contexts; see the [LLVM Programmer's Manual](https://llvm.org/docs/ProgrammersManual.html#the-llvmcontext-class). The transferable principle is scoped object identity under a shared owner, not copying LLVM's entire IR or execution design. For VJ, a shared immutable declaration catalogue allows execution policies to reference an admitted owner instead of reconstructing its identity from all instructions. The cost is explicit lifetime management and transactional revision handling.

The [libsodium SHA-256 source](https://github.com/jedisct1/libsodium/blob/master/src/libsodium/crypto_hash/sha256/cp/hash_sha256_cp.c) supplies the existing compression implementation. Changing hash libraries could reduce hashing cost but would not remove duplicate catalogue ownership. No hardware-acceleration performance claim is made.

## Proposed boundary and invariants

A checked declaration catalogue is admitted once and owns immutable declaration records. The program and compilation policy share this exact owner. Strategies are constructed from an admitted catalogue handle, never from an unrelated raw program view that is authenticated later. A raw external ABI view is copied and validated at admission; pointer equality of caller-owned transient tables is insufficient. Handles include owner lifetime and revision authority, rather than naked recyclable addresses.

Function identities are catalogue-scoped ordered indices. The layout, capture/type authorities, lazy-body declaration, and accepted prefix remain part of the admitted owner contract. Lazy body publication cannot change the declaration identity. No full static semantic check is deferred or removed. Serialization/cache integrity remains a separate boundary and may retain content hashes.

Append owns a provisional immutable tail, validates it and reserves execution/code metadata before publication. Commit publishes the catalogue revision and all dependent tables together without allocation or callbacks. Abandonment destroys only provisional state. Active execution and conflicting admission reject mutation. Program and strategy observers cannot see a partial tail.

The owner must outlive all strategies, executables, publication jobs and active frames that refer to its declarations. Closing a session drains jobs and execution before releasing the catalogue. Wrong-owner and stale-revision handles fail before mutation. Cross-thread catalogue mutation remains prohibited by the existing serialized session contract.

## Migration and acceptance

1. Introduce the immutable declaration owner and admit raw views into it once.
2. Change strategy construction and append preparation to consume the shared owner/revision. Preserve standalone strategy tests through the same admission API.
3. Remove independent strategy declaration copying, content-match registration and unconditional runtime hashing when no longer needed by any consumer.
4. Verify wrong-owner/stale-revision rejection, append rollback and atomic commit, lazy bodies, closure/type authority, code publication and lifetime safety.
5. Run the exact new product's semantic, expanded source/artifact read, write/fault, clean-install and paired performance gates.

Expected benefit: remove the added catalogue-authentication startup work. The approximately 6 ms measured preparation residual is a hypothesis ceiling, not a guaranteed gain. Sustained request CPU improvement is not predicted from removing admission hashes. Expanded performance, cancellation and installation requirements remain unchanged.


## Implemented checkpoint

The program now owns shared immutable `DeclaredFunctionRecord` objects. Each record copies and rebinds all five declared ABI tables once, independently of transient caller memory. Strategies consume the program's exact handles at bootstrap and the provisional program handles during append. Catalogue matching compares ordered shared record identity plus layout, with idle/size checks retained. Independently constructed equal-content records are rejected. Subset compiler remapping still owns a necessary transformed copy; it no longer computes authentication digests.

The runtime digest implementation and golden-encoding test were removed after the final consumer migrated. Replacement ownership tests cover every pointed-to table, caller mutation isolation, shared lifetime, independent-record identity and missing-table rejection. Code review found no actionable ownership/publication defect.

Current acceptance evidence: `../plan/evidence/cpp-shared-declaration-final-components-20261008T034343Z/`. Tiered catalogue/revision gates and sanitizer-enabled typed interpreter/append/record gates passed, with unchanged scoped source hashes. Exact product and benchmark acceptance are separate acquisitions. This checkpoint makes no measured performance claim.


## Product evidence checkpoint

The exact new product passed semantic and representative source/artifact read/write gates. Ten scored small-read rounds restored startup to a paired predecessor ratio of 1.00004. The unscored preparation pair measured 2.284458 ms for the shared-record product and 2.114917 ms for the predecessor; buffered digest preparation previously remained 8.253417 ms.

The additional immutable declaration storage increased paired RSS approximately 3.6%. Sustained CPU remains approximately 0.8% higher and throughput 1.4% lower than the predecessor. This decision resolves the measured startup authentication regression, not the remaining request execution cost or the entire production goal.
