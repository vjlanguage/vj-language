# Code Review Process

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document describes the code review process for the VJ Language project. Code review is essential for maintaining code quality, sharing knowledge, and catching bugs early.

## Table of Contents

- [Overview](#overview)
- [When Review is Required](#when-review-is-required)
- [Roles and Responsibilities](#roles-and-responsibilities)
- [Review Process](#review-process)
- [Review Guidelines](#review-guidelines)
- [Automated Checks](#automated-checks)
- [Escalation](#escalation)
- [Metrics](#metrics)

---

## Overview

### Goals of Code Review

1. **Quality**: Catch bugs, security issues, and design problems early
2. **Knowledge Sharing**: Spread understanding of the codebase across the team
3. **Consistency**: Ensure code follows project standards
4. **Mentorship**: Help contributors improve their skills
5. **Documentation**: Review process creates a record of design decisions

### Principles

- **Be respectful**: Critique code, not people
- **Be constructive**: Suggest improvements, don't just point out problems
- **Be timely**: Respond to review requests within 24-48 hours
- **Be thorough**: Take the time to understand the change
- **Be open**: Accept feedback gracefully

---

## When Review is Required

### Always Required
- All changes to `main` or `develop` branches
- Any change to public APIs
- Security-related changes
- Changes affecting build or CI
- Changes to documentation

### Review Thresholds

| Change Size | Reviewers Required | Time Limit |
|-------------|-------------------|------------|
| Trivial (< 10 lines) | 1 reviewer | 24 hours |
| Small (10-100 lines) | 1 reviewer | 48 hours |
| Medium (100-500 lines) | 2 reviewers | 72 hours |
| Large (> 500 lines) | 2+ reviewers | 1 week |

### Exceptions
- Critical security fixes (expedited review, post-merge review acceptable)
- Automated dependency updates (CI must pass)
- Documentation typo fixes (single reviewer, fast-track)

---

## Roles and Responsibilities

### Author
- Write clear, well-tested code
- Provide comprehensive PR description
- Respond to feedback promptly
- Make requested changes or explain why not
- Keep PRs focused and reasonably sized

### Reviewer
- Review within agreed time limits
- Provide actionable, constructive feedback
- Approve only when satisfied with quality
- Follow up on requested changes
- Help author understand issues

### Maintainer
- Final approval authority
- Resolve disputes between author and reviewer
- Ensure standards are followed
- Merge approved PRs
- Monitor review queue health

---

## Review Process

### Step 1: Prepare the PR

Before requesting review:

1. **Self-review**: Review your own code first
2. **Tests pass**: Ensure all CI checks pass
3. **Clean commits**: Organize and squash commits appropriately
4. **Description**: Write a clear PR description

#### PR Description Template

```markdown
## Summary
Brief description of what this PR does.

## Motivation
Why is this change needed?

## Changes
- List of specific changes made
- Organized by area or file

## Testing
How was this tested?
- [ ] Unit tests added/updated
- [ ] Integration tests pass
- [ ] Manual testing performed

## Breaking Changes
Does this introduce any breaking changes? If yes, describe.

## Related Issues
Closes #123
Related to #456

## Screenshots (if applicable)
Include any relevant screenshots or output.

## Checklist
- [ ] Code follows project style guidelines
- [ ] Self-review completed
- [ ] Documentation updated
- [ ] Tests added for new functionality
- [ ] All tests pass
```

### Step 2: Request Review

1. Open PR against appropriate base branch
2. Assign reviewers (or let maintainers assign)
3. Add appropriate labels
4. Link related issues

### Step 3: Review the Code

Reviewers should:

1. **Understand the context**: Read the PR description and linked issues
2. **Review the design**: Is the approach sound?
3. **Check the implementation**: Does the code work correctly?
4. **Verify testing**: Are there adequate tests?
5. **Check style**: Does it follow standards?
6. **Leave comments**: Use inline comments for specific issues

#### Comment Types

Use prefixes to indicate comment type:

- `[BLOCKING]` - Must be addressed before merge
- `[SUGGESTION]` - Optional improvement
- `[QUESTION]` - Need clarification
- `[NIT]` - Minor style issue
- `[PRAISE]` - Positive feedback

```markdown
[BLOCKING] This function can return NULL but callers don't check.
Consider adding a NULL check or documenting the precondition.

[SUGGESTION] You could simplify this using the new arena allocator:
```c
void* ptr = arena_alloc(arena, size);
```

[NIT] Extra blank line here.

[PRAISE] Nice refactoring of the error handling! Much cleaner now.
```

### Step 4: Address Feedback

Authors should:

1. Respond to all comments
2. Make requested changes
3. Mark conversations as resolved
4. Request re-review if needed

Response options:
- **Fixed**: Made the suggested change
- **Won't fix**: Explain why (with reasoning)
- **Question**: Ask for clarification
- **Acknowledged**: For suggestions you'll consider later

### Step 5: Approve and Merge

When approved:

1. Squash commits if appropriate
2. Ensure final CI pass
3. Merge using "Squash and Merge" or "Rebase and Merge"
4. Delete branch after merge
5. Close related issues

---

## Review Guidelines

### What to Look For

#### Correctness
- [ ] Does the code do what it claims?
- [ ] Are edge cases handled?
- [ ] Are error conditions properly managed?
- [ ] Is the algorithm correct?

#### Design
- [ ] Is the design appropriate for the problem?
- [ ] Is the code modular and extensible?
- [ ] Does it follow SOLID principles?
- [ ] Are abstractions at the right level?

#### Security
- [ ] Is input validated?
- [ ] Are there potential buffer overflows?
- [ ] Is sensitive data protected?
- [ ] Are there injection vulnerabilities?

#### Performance
- [ ] Are there obvious performance issues?
- [ ] Is memory usage reasonable?
- [ ] Are hot paths optimized?
- [ ] Are appropriate data structures used?

#### Testing
- [ ] Are new features tested?
- [ ] Are edge cases covered?
- [ ] Do tests actually test the functionality?
- [ ] Are tests maintainable?

#### Style
- [ ] Does code follow project standards?
- [ ] Are names clear and descriptive?
- [ ] Is the code readable?
- [ ] Are comments appropriate?

#### Documentation
- [ ] Are public APIs documented?
- [ ] Are complex algorithms explained?
- [ ] Is README updated if needed?

### Review Anti-Patterns

**Avoid:**
- Nitpicking style when there are larger issues
- Bikeshedding on minor decisions
- Blocking on personal preferences
- Being vague ("this is wrong" without explanation)
- Being harsh or dismissive
- Reviewing too quickly without understanding

### Giving Good Feedback

**Do:**
- Explain the "why" behind suggestions
- Provide examples or alternatives
- Acknowledge good work
- Ask questions instead of making assumptions
- Be specific about what needs to change

**Examples:**

```markdown
❌ Bad: "This is confusing."

✅ Good: "This function does multiple things. Consider splitting it into 
`parse_header()` and `validate_header()` for better testability."

❌ Bad: "Fix the error handling."

✅ Good: "The file handle isn't closed in the error path on line 45. 
This could lead to resource leaks. Consider using a goto cleanup pattern."
```

---

## Automated Checks

All PRs must pass these automated checks before review:

### Required Checks
- **Build**: `zig build` succeeds
- **Tests**: `zig build test` passes
- **Format**: Code is properly formatted
- **Lint**: No new warnings from linters

### Optional Checks
- **Coverage**: No significant coverage decrease
- **Benchmarks**: No performance regressions
- **Documentation**: Doc generation succeeds

### CI Status

| Check | Blocking? | Description |
|-------|-----------|-------------|
| build | Yes | Must compile successfully |
| test | Yes | All tests must pass |
| format | Yes | Must follow code style |
| lint | Yes | No new lint warnings |
| coverage | No | Informational |
| benchmark | No | Informational |

---

## Escalation

### When to Escalate

- Reviewer and author cannot reach agreement
- Review is blocking for too long
- Security or safety concerns
- Unclear ownership

### Escalation Path

1. **Discussion**: Try to resolve in PR comments
2. **Sync Meeting**: Have a quick call/chat
3. **Maintainer Review**: Ask a maintainer to mediate
4. **Team Discussion**: Bring to team meeting if needed

### Resolution

- Maintainer decision is final for code questions
- Document the decision in the PR
- Update standards if pattern emerges

---

## Metrics

### Review Health Metrics

We track these metrics to ensure healthy review process:

| Metric | Target | Current |
|--------|--------|---------|
| Time to first review | < 24 hours | - |
| Review cycle time | < 72 hours | - |
| PR size (lines) | < 400 | - |
| Comments per PR | 3-10 | - |
| Approval rate | > 80% first review | - |

### Review Load

- Each reviewer: 3-5 reviews per week maximum
- Rotate review duties to share knowledge
- Balance review load across team

### Continuous Improvement

- Monthly review of metrics
- Retrospective on difficult reviews
- Update process based on feedback

---

## Tools

### GitHub Features
- **Required reviewers**: Configure in branch protection
- **CODEOWNERS**: Auto-assign reviewers by path
- **Review templates**: Standard review checklists
- **Labels**: Categorize PR type and status

### CODEOWNERS File

```
# Default owners
* @vj-lang/core-team

# Specific areas
/src/parser/ @parser-expert
/src/vm/ @vm-expert
/docs/ @docs-team
/benchmarks/ @performance-team
```

---

## Quick Reference

### For Authors
1. Write good PR description
2. Self-review first
3. Keep PRs small and focused
4. Respond to feedback within 24 hours
5. Don't take feedback personally

### For Reviewers
1. Review within 48 hours
2. Be thorough but not nitpicky
3. Use comment prefixes
4. Provide actionable feedback
5. Approve when satisfied

### For Maintainers
1. Monitor review queue
2. Resolve disputes
3. Ensure standards followed
4. Merge approved PRs
5. Track metrics

---

*Last updated: January 2026*
