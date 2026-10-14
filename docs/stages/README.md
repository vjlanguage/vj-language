# vjlanguage Development Roadmap - All Stages Overview

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Project Overview

vjlanguage is a high-performance script programming language implemented in C++20 with Zig as the build system, designed for game development, web development, and other performance-critical scenarios.

> **Roadmap status.** This is a historical implementation-stage index, not the
> owner of current product priority. Current work is ordered by
> [`docs/plan/vj-product-direction-2026-07-18.md`](../plan/vj-product-direction-2026-07-18.md): portable VJ Language Platform delivery, grammar-contract closure, then the separate VJ Workflow Platform, Canvas, and distributed-control-plane tracks. Stage 9 remains the GA evidence and release-gate track for the existing VJ public line.

## Development Timeline

**Total Estimated Duration**: 60-82 weeks (~14-19 months)

## Stage Progression

### Stage 1: Foundation & Core Infrastructure
**Duration**: 4-6 weeks  
**Files**: [stage1-todo.md](stage1-todo.md)

**Key Deliverables**:
- Lexer implementation
- Core data structures
- Project infrastructure
- Testing framework
- Basic documentation

**Why This First**: Without tokenization and project structure, nothing else can be built.

---

### Stage 2: Parser & Abstract Syntax Tree
**Duration**: 6-8 weeks  
**Files**: [stage2-todo.md](stage2-todo.md)

**Key Deliverables**:
- Complete parser
- AST generation
- Error recovery
- Syntax documentation

**Why This Next**: Parser builds on lexer, transforms tokens into meaningful structures.

---

### Stage 3: Semantic Analysis & Type System
**Duration**: 6-8 weeks  
**Files**: [stage3-todo.md](stage3-todo.md)

**Key Deliverables**:
- Type checker
- Symbol table
- Name resolution
- Semantic validation

**Why This Next**: Ensures code correctness beyond syntax before code generation.

---

### Stage 4: Intermediate Representation & Code Generation
**Duration**: 8-10 weeks  
**Files**: [stage4-todo.md](stage4-todo.md)

**Key Deliverables**:
- IR design and implementation
- AST to IR translation
- Basic optimizations
- Bytecode generation

**Why This Next**: Transforms validated AST into executable form.

---

### Stage 5: Runtime System & Virtual Machine
**Duration**: 10-12 weeks  
**Files**: [stage5-todo.md](stage5-todo.md)

**Key Deliverables**:
- Virtual machine
- Bytecode interpreter
- Garbage collector
- Memory management
- Standard library
- FFI support

**Why This Next**: Enables actual program execution.

---

### Stage 6: Advanced Features & Tooling
**Duration**: 10-14 weeks  
**Files**: [stage6-todo.md](stage6-todo.md)

**Key Deliverables**:
- Module system
- Package manager
- Language server (LSP)
- IDE integrations
- Developer tools (formatter, linter)
- Testing framework
- Documentation generator

**Why This Next**: Makes language usable for real projects and development teams.

---

### Stage 7: Optimization & Production Readiness
**Duration**: 12-16 weeks  
**Files**: [stage7-todo.md](stage7-todo.md)

Stage 7 completion reflects implementation breadth and production-hardening progress, not public GA certification.
Use [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for current public maturity and release-certification wording.

**Key Deliverables**:
- Performance optimizations
- Native code generation
- Security hardening
- Comprehensive testing
- Complete documentation
- Release preparation

**Why This Last**: Polishes everything for production use and public release.

---

### Stage 8: Grammar Completion & Language Features
**Duration**: 8-12 weeks  
**Files**: [stage8-todo.md](stage8-todo.md)

**Key Deliverables**:
- Grammar completeness
- Advanced language features
- Runtime validation for newer syntax
- Feature-level test coverage

**Why This Parallel Stage Exists**: Parsing/features continued advancing even while Stage 7 production hardening remained incomplete.

---

### Stage 9: Productization & GA Release
**Duration**: 8-16 weeks  
**Files**: [stage9-product-release-todo.md](stage9-product-release-todo.md), [stage9-ga-launch-gate.md](stage9-ga-launch-gate.md), [stage9c-express-commercial-readiness.md](stage9c-express-commercial-readiness.md), [stage9c-express-execution-todo.md](stage9c-express-execution-todo.md)

**Key Deliverables**:
- Flake-free core stability
- Deterministic module / IR compilation model
- Stdlib workaround removal via root-cause fixes
- Cross-platform release validation
- Install / upgrade / semver / changelog operations
- Public GA release checklist
- Launch-blocking work order for the minimum honest GA candidate
- Express commercial readiness work order for sellable backend-framework scope

**Why This Final Stage Exists**: The repo now has broad implementation coverage, but public product release still needs a dedicated execution stage beyond component completion. See [stage7-production-readiness-assessment.md](stage7-production-readiness-assessment.md).

---

## Critical Path Dependencies

```
Stage 1 (Lexer) 
    ↓
Stage 2 (Parser) 
    ↓
Stage 3 (Semantic Analysis)
    ↓
Stage 4 (IR & Codegen)
    ↓
Stage 5 (Runtime & VM)
    ↓
Stage 6 (Tools & Ecosystem)
    ↓
Stage 7 (Optimization & production gates)
    ↓
Stage 8 (Grammar & advanced features)
    ↓
Stage 9 (Productization & GA release)
```

## Resource Requirements

### Team Composition (Recommended)
- **Stage 1-3**: 1-2 compiler engineers
- **Stage 4-5**: 2-3 compiler/runtime engineers
- **Stage 6**: 2-3 tooling engineers + 1 documentation writer
- **Stage 7**: 3-4 engineers + 1 QA + 1 community manager

### Skills Required
- Compiler design and implementation
- C/C++/Zig programming
- Data structures and algorithms
- Virtual machine design
- Garbage collection
- Performance optimization
- Security practices
- Technical writing

## Milestone Tracking

### Milestone 1: First Program Execution
**Target**: End of Stage 5  
**Criteria**: Hello World runs successfully

### Milestone 2: Developer Tools Ready
**Target**: End of Stage 6  
**Criteria**: Can develop real projects with proper tooling

### Milestone 3: Public Release
**Target**: End of Stage 9  
**Criteria**: Stage 9 launch-blocking work is closed, release evidence is archived, and the public GA tag is justified by the release owner docs

> **2026-06-17 revision**: Milestone 3 is now tracked in Stage 9. Component work (JIT, LLVM, tests) is largely done; public release still depends on stability hardening, module compile model hardening, workaround removal, release matrix validation, ecosystem readiness, and doc consistency. See [stage9-product-release-todo.md](stage9-product-release-todo.md).

## Current Position (2026-06-17)

**Truth-Source Status**: Historical/current roadmap index only. Treat stage completion here as implementation breadth/history, and use [docs/project/RELEASE.md](../project/RELEASE.md) as the canonical owner for current Stage 9 release-readiness truth.

| Stage | Honest status |
|-------|----------------|
| 1–5 Foundation → VM | Largely complete |
| 6 Tools & ecosystem | Skeleton complete; thin ecosystem |
| 7 Production readiness | Component delivery largely done; GA blockers remained |
| 8 Grammar & features | Parsing ~complete; runtime validation ongoing |
| 9 Productization & GA release | In progress; current launch-blocking execution stage |

**Language maturity**: Alpha / early Beta — not GA.
**Current release identity**: `v1.0.0-beta.1` prerelease.

Stages 1-8 describe implementation breadth and historical completion, not public release certification.

Stage 9 is the active release-readiness and GA-closing stage for the current public line.

Treat [docs/project/RELEASE.md#current-public-maturity-model](../project/RELEASE.md#current-public-maturity-model) as the canonical owner for public maturity-model wording.

Treat [docs/project/RELEASE.md](../project/RELEASE.md) as the canonical owner for release status, version identity, supported platforms, and prerelease/GA wording. Older roadmap stages describe implementation history, not public release certification.

Recent stability work: cross-module express SIGSEGV fixed via `ir_compile_module_support()` (module globals + internal helpers before imported entry points). Verification: 500/500 `testCrossModuleFix.vj`, `test-w15-backend` 64/64.


## Key Metrics

Track these throughout development:

| Metric | Stage 1-2 | Stage 3-4 | Stage 5-6 | Stage 7 |
|--------|-----------|-----------|-----------|---------|
| Code Coverage | 80%+ | 85%+ | 90%+ | 95%+ |
| Compilation Speed | N/A | N/A | 1000 LOC/s | 5000 LOC/s |
| Memory Usage | N/A | N/A | < 100MB | < 50MB |
| Bug Count | < 10 | < 20 | < 10 | 0 critical |

## Risk Management

### High-Risk Areas
1. **Garbage Collector** (Stage 5): Complex, bug-prone
2. **Type System** (Stage 3): Can become overcomplicated
3. **Performance** (Stage 7): May not meet targets
4. **Community Adoption** (Post-Stage 7): Unknown demand

### Mitigation Strategies
- Regular code reviews
- Extensive testing at each stage
- Early performance benchmarking
- Community feedback loops
- Iterative development

## Decision Points

### After Stage 2
**Question**: Is the syntax intuitive and learnable?  
**Action**: User testing with sample code

### After Stage 4
**Question**: Is the IR design extensible?  
**Action**: Prototype advanced features

### After Stage 5
**Question**: Is performance acceptable?  
**Action**: Benchmark against competitors

### After Stage 6
**Question**: Is developer experience good?  
**Action**: Beta testing with developers

## Parallel Workstreams

Some tasks can run in parallel:

**Stages 4-5**:
- IR development (main thread)
- Standard library design (parallel)
- Documentation writing (parallel)

**Stages 6-7**:
- Optimization work (main thread)
- Tooling development (parallel)
- Community building (parallel)

## Success Criteria by Stage

| Stage | Must Have | Nice to Have |
|-------|-----------|--------------|
| 1 | Working lexer | Syntax highlighting |
| 2 | Complete parser | AST visualization |
| 3 | Type checking | Type inference |
| 4 | IR generation | Advanced optimizations |
| 5 | Working VM | JIT compilation |
| 6 | LSP server | Multiple editor support |
| 7 | Native compilation | WASM target |

## Post-Release Plans

### Version 1.x
- Bug fixes
- Performance improvements
- Community feedback integration

### Version 2.x
- Advanced features (requested by community)
- Additional standard libraries
- Enhanced tooling

### Future Research
- Advanced type system features
- Effect systems
- Formal verification
- Novel optimization techniques

## Getting Started

1. Review [docs/README.md](../README.md) for the maintained documentation index and current plan entrypoints
2. Use [docs/plan/](../plan/) for active roadmap and plan documents
3. Start with [stage1-todo.md](stage1-todo.md)
4. Complete each stage before moving to next
5. Regular reviews at stage transitions
6. Adjust timelines based on actual progress

## Documentation Structure

```
vj-language/
├── docs/
│   ├── README.md              # Maintained documentation index
│   ├── plan/                  # Active roadmap and plan documents
│   └── stages/
│       ├── README.md          # This file
│       ├── stage1-todo.md     # Foundation
│       ├── stage2-todo.md     # Parser
│       ├── stage3-todo.md     # Semantics
│       ├── stage4-todo.md     # IR & Codegen
│       ├── stage5-todo.md     # Runtime
│       ├── stage6-todo.md     # Tooling
│       └── stage7-todo.md     # Optimization
└── [implementation files]
```

## Notes

- Each stage builds on previous stages
- Don't skip stages or rush through
- Regular testing and validation at each step
- Document decisions and rationale
- Seek feedback early and often
- Iterate and improve continuously

## Contact & Support

- **Issues**: Use GitHub issue tracker
- **Discussions**: Community forum
- **Contributors**: See CONTRIBUTING.md
- **Security**: security@vjlanguage.org

---

**Last Updated**: July 2, 2026  
**Status**: Historical implementation-stage roadmap index  
**Current Direction Owner**: [VJ Product Direction](../plan/vj-product-direction-2026-07-18.md)  
**Stage 9 Role**: Maintain GA evidence and release gates for the existing public line; it is not the sole project milestone.
