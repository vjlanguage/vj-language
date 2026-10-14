# VJ Language C++ Migration - Complete Planning Documentation Index

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## 📖 Document Overview

This directory contains complete planning documents for migrating VJ Language from C to C++. All documentation is ready and available to the development team for reference.

## Active native-source purge plan

The current breaking-change execution plan is
[C++20 Native Source Purge Matrix](../../plan/cpp20-native-source-purge-matrix.md).
It defines the B0–B10 sub-matrices for removing all project-owned C API,
`.h`/`.c` source residue, and `extern "C"`. Older documents in this directory
describe historical migration context and must not override that checklist.

### Document structure

```
docs/migration/cpp20/
├── README.md ← This document
├── cpp-migration-strategy.md ← Strategy and Background
├── cpp-migration-roadmap.md ← 20-week implementation roadmap
├── cpp-features-guide.md ← C++ feature application
├── cpp-migration-steps.md ← Step-by-step implementation guide
├── build-system-guide.md ← Build System and CI/CD
└── quick-reference.md ← Quick Reference and Cheatsheet

docs/design/
├── architecture-decisions.md ← Key Architecture Decisions (ADR)
└── design-patterns-guide.md ← Detailed explanation of design patterns
```

---

## 🎯 Quick Navigation

### 📋 I am a project manager
**Need to know the overall plan and timeline? **

1. Read first: [cpp-migration-strategy.md](cpp-migration-strategy.md)
- Reasons and goals for migration
- Expected benefits and risks
- Advanced schedule

2. Read again: [cpp-migration-roadmap.md](cpp-migration-roadmap.md)
- 20-week detailed roadmap
- Specific tasks each week
- Milestones and checkpoints

3. Reference: [build-system-guide.md](build-system-guide.md)
- CI/CD settings
- Release process
- Performance tracking

### 👨‍💻 I am a developer
**Need to start coding migration? **

1. Read first: [quick-reference.md](quick-reference.md)
- Quick start commands
- Common code patterns
- Common traps

2. Read again: [cpp-migration-steps.md](cpp-migration-steps.md)
- Week 1: Toolchain setup (required reading)
- Selected module migration steps
- Checklist before/during/post-migration

3. Reference:
- [design-patterns-guide.md](../../design/design-patterns-guide.md) - Design ideas
- [cpp-features-guide.md](cpp-features-guide.md) - Code example
- [architecture-decisions.md](../../design/architecture-decisions.md) - Design decisions

### 🏗️ I am an architect
**Need to review the overall design? **

1. Must read: [architecture-decisions.md](../../design/architecture-decisions.md)
- 8 key ADRs
- The context, options, and consequences of each decision

2. Reference: [design-patterns-guide.md](../../design/design-patterns-guide.md)
- Visitor mode (AST traversal)
- Strategy mode (code generation backend)
- Builder mode (IR build)
- Application of 6 other modes

3. Understand: [cpp-features-guide.md](cpp-features-guide.md)
- Modern C++ application in VJ

### 🧪 I am QA/Tester
**Need to verify migration quality? **

1. Read first: [build-system-guide.md](build-system-guide.md)
- Test configuration
- Sanitizers check
- CI/CD workflow

2. Reference: [cpp-migration-roadmap.md](cpp-migration-roadmap.md)
- Weekly verification steps
- Performance benchmark checkpoints
- Test coverage requirements

---

## 📚 Document details

### 1. `cpp-migration-strategy.md`
**Purpose**: Strategic Planning and Background
**Readers**: Decision makers, management, architects
**Contents**:
- Why move to C++?
- Expected benefits (code quality, performance, maintainability)
- Risk analysis and mitigation options
- Advanced schedule (phases)

**When to use**:
-Need to demonstrate the necessity of migration
- Plan team resources
- Report to management

### 2. `cpp-migration-roadmap.md`
**Purpose**: Detailed 20-week implementation roadmap
**Reader**: Project Manager, Development Lead
**Contents**:
- Tasks divided by week
- Module migration order
- Milestones and deliverables
- Weekly verification steps

**When to use**:
- Plan iterations and milestones
- Track progress
- Assign team tasks

### 3. `design-patterns-guide.md`
**Purpose**: A practical guide to design patterns in the VJ compiler
**Reader**: Architect, Senior Developer
**Contents**:
- Detailed explanation of 6 core design patterns:
1. **Visitor** - AST traversal
2. **Strategy** - Code generation backend
3. **Builder** - IR build
4. **Factory** - Object creation
5. **Singleton** - global resource
6. **Template Method** - Optimization Pass
- SOLID principle mapping

**When to use**:
- Design new modules
- Refactor existing code
- Conduct code reviews

**Code Example**: Complete C++ implementation

### 4. `cpp-features-guide.md`
**Purpose**: Application of modern C++ features in VJ
**Readers**: Developers, Code Reviewers
**Contents**:
- Practical applications of 10 C++ features:
1. Memory management (RAII, smart pointers)
2. Containers and STL algorithms
3. Iterators and range loops
4. String processing
5. Exceptions vs error codes
6. Mobile semantics and perfect forwarding
7. Templates and Generic Programming
  8. Type Traits
  9. `constexpr`
10. Type safety enhancement (`optional`, `variant`)
- C vs C++ comparison
- Performance considerations
- Priority matrix

**When to use**:
- Learn how to apply C++ features in VJ
- Write efficient C++ code
- Reference standards during code review

**Code Examples**: rich code snippets and comparisons

### 5. `cpp-migration-steps.md`
**Purpose**: Step-by-step migration implementation guide
**Readers**: Developers, Technical Leads
**Contents**:
- Week 1 detailed steps: tool chain, interop layer, compilation configuration
- Week 2: Utils module migration (full example)
- Week 3-4: Parser and Lexer migration (framework)
- Common migration steps (applies to all modules)
- Migration Checklist
- Progress tracking sheet

**When to use**:
- Start the actual migration work
- Mentor new members
- Verify migration process

**Code Example**: C → C++ migration comparison

### 6. `build-system-guide.md`
**Purpose**: Build system and CI/CD configuration
**Readers**: DevOps, Build Engineers, Developers
**Contents**:
- `build.zig` complete configuration
- Makefile quick reference
- GitHub Actions CI/CD workflow
- Platform specific settings (Linux, macOS, Windows)
- Compilation checklist
- Common compilation errors and solutions
- Sanitizers configuration
- Release build process
- Performance benchmark tracking

**When to use**:
- Set up development environment
- Configure CI/CD
- Debugging compilation issues
- Prepare for release

**Configuration File**: Complete Zig, Makefile, YAML examples

### 7. `architecture-decisions.md`
**Purpose**: Key Architectural Decision Records (ADR)
**Readers**: Architects, Code Reviewers
**Contents**:
- 8 key decisions in ADR format:
1. **ADR-001**: Error handling method (mixed exception + result)
2. **ADR-002**: Memory Management (RAII+Arena)
3. **ADR-003**: Namespace structure (hierarchy)
4. **ADR-004**: Inheritance vs combination (combine first)
5. **ADR-005**: STL vs Custom (Full STL)
6. **ADR-006**: C++ Standard (C++20)
7. **ADR-007**: Exceptionally safe (strong guarantee)
8. **ADR-008**: Multithreading (not used)
- Each ADR contains: background, options, results, follow-up, risks

**When to use**:
- Understand the rationale for design decisions
- Evaluate the impact of design changes
- Conduct architectural review

**Format**: Standard ADR format

### 8. `quick-reference.md`
**Purpose**: Developer quick reference and cheatsheet
**Readers**: All developers
**Contents**:
- Quick start commands
- Code conventions (naming, comments)
- 8 examples of common coding patterns
- Debugging skills
- Migration checklist
- Common pitfalls and solutions
- Performance optimization suggestions
- Workflow examples
- Progress report template
- Learning resources

**When to use**:
- Daily development work
- Forgot a command or syntax
- Quickly find best practices

**Format**: tables, code blocks, lists

---

## 🔄 Relationship between documents

```
cpp-migration-strategy.md
↓(strategic basis)
├→ cpp-migration-roadmap.md (detailed roadmap)
│ ├→ cpp-migration-steps.md (specific implementation)
│ └→ build-system-guide.md (Tool Support)
    │
└→ architecture-decisions.md (design decisions)
├→ design-patterns-guide.md (pattern application)
├→ cpp-features-guide.md (Technical Application)
└→ quick-reference.md (development reference)
```

---

## ⏰ Suggested reading order

### First reading (global understanding) - 2-3 hours
1. `cpp-migration-strategy.md` - understand why
2. `cpp-migration-roadmap.md` - Know when to do it
3. `build-system-guide.md` - learn how (tools)

### Before the project starts (in-depth understanding) - 4-5 hours
1. `architecture-decisions.md` - Understanding design decisions
2. `design-patterns-guide.md` - Understanding pattern application
3. `cpp-features-guide.md` - Understand technical solutions

### During development (daily reference)
1. `quick-reference.md` - Quick query
2. `cpp-migration-steps.md` - execute step by step
3. Other documents - in-depth understanding

---

## 📊 Document statistics

| Documentation | Number of Lines | Sections | Code Examples |
|------|------|------|---------|
| cpp-migration-strategy.md | ~400 | 8 | 5+ |
| cpp-migration-roadmap.md | ~600 | 20 | 10+ |
| design-patterns-guide.md | ~800 | 6 + appendices | 30+ |
| cpp-features-guide.md | ~950 | 10 + appendices | 40+ |
| cpp-migration-steps.md | ~700 | 8 + instances | 25+ |
| build-system-guide.md | ~600 | 8+ configurations | 15+ |
| architecture-decisions.md | ~500 | 8 ADR | 10+ |
| quick-reference.md | ~500 | 10+ templates | 30+ |
| **Total** | **~5050** | **70+** | **165+** |

---

## 🎯 Key checkpoints

### Team preparation phase
- [ ] Read by all members `cpp-migration-strategy.md`
- [ ] The technical team has read `architecture-decisions.md`
- [ ] Developer read `quick-reference.md`

### Week 1 Launch
- [ ] The build system is configured as per `build-system-guide.md`
- [ ] C++ interop layer implemented (week 1 task)
- [ ] The first test compiles successfully

### Before module migration
- [ ] The module leader has read the relevant design pattern chapters
- [ ] Migration plan has been developed (refer to `cpp-migration-steps.md`)
- [ ] Checklist prepared

### Performance verification
- [ ] Benchmark established (refer to `build-system-guide.md`)
- [ ] No performance regression (±3%)
- [ ] Sanitizers check passed

---

## 🔗 Related resources

### Internal documentation
- `README.md` - project overview
- `CLAUDE.md` - VJ Development Guide
- `docs/design/architecture-overview.md` - Overview of the current architecture
- `docs/design/` - Design documentation

### External resources
- C++ standard library documentation: https://en.cppreference.com/
- C++ Core Guidelines: https://github.com/isocpp/CppCoreGuidelines
- Design patterns: https://refactoring.guru/design-patterns

---

## 📝 Use these documents

### Document maintenance
- Regular updates (weekly review of migration progress)
- Record deviations from plan
- Updated progress tracking table

### Feedback and improvements
- Found something wrong or unclear? → Create Issue
- Is there a better solution? → Submit PR
- Need clarification? → Discussion board

### Version Control
All documentation is in version control:
```bash
git log --oneline docs/migration/cpp20 docs/design
git diff docs/migration/cpp20/<document>.md
```

---

## 🎓 Training and knowledge sharing

### New member training process
1. **Day 1**: Read `cpp-migration-strategy.md` + `quick-reference.md`
2. **Day 2**: Study `design-patterns-guide.md` and `cpp-features-guide.md`
3. **Day 3**: Follow `cpp-migration-steps.md` for your first coding exercise
4. **Day 4-5**: Actual migration tasks

### Regular synchronization meeting
- Progress sync once a week
- Technical seminars (design decisions, architectural issues)
- Code review meeting (migration quality)

---

## 📞 Get help

### Problem classification

| Question Type | Reference Documentation |
|---------|--------|
| "Why migrate?" | cpp-migration-strategy.md |
| "How to start coding?" | quick-reference.md + cpp-migration-steps.md |
| "Why is this decision made this way?" | architecture-decisions.md |
| "How to use design patterns?" | design-patterns-guide.md |
| "How to use this C++ feature?" | cpp-features-guide.md |
| "How to deal with compilation failure?" | build-system-guide.md |
| "How is the project progress?" | cpp-migration-roadmap.md |
| "Having a FAQ?" | quick-reference.md |

---

## ✅ Last check

Before starting the migration, make sure:

- [ ] You have found the correct document
- [ ] You understand the purpose and audience of the document
- [ ] You know where to find specific information
- [ ] You understand the relationships between documents
- [ ] You can quickly navigate to the desired section

**Good luck with the migration! ** 🚀

---

**Document last updated**: February 2026

**Version**: v1.0 - Initial full version

**Maintainer**: VJ Compiler Team
