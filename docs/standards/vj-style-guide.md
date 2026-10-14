# VJ Source Style Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

This document defines the naming policy for user-facing VJ source code.

## Product rule

VJ is a product language, not an internal C API.

Its visible source surface must read like a modern application language, not like transplanted C helper code.

For GA, `snake_case` must not remain the default naming style for VJ source files, exported APIs, examples, or standard-library entrypoints.

## Naming policy

| Element | Required convention | Example |
|---------|---------------------|---------|
| File names | `lowerCamelCase.vj` by default | `httpServer.vj`, `lambdaRouter.vj` |
| Module names | `lowerCamelCase` | `expressApp`, `mathUtils` |
| Functions | `lowerCamelCase` | `createRequest()`, `appCreate()` |
| Variables | `lowerCamelCase` | `requestPath`, `statusCode` |
| Fields | `lowerCamelCase` | `handlerName`, `maxAge` |
| Types / structs / enums | `PascalCase` | `Request`, `Response`, `RouterMatch` |
| Constants intentionally exposed as constants | `UPPER_CASE` only when truly constant-like | `HTTP_OK` |
| Internal compatibility aliases | temporary only, tracked, and blocked from GA | `app_create` |

## What is not allowed for GA

- new VJ APIs introduced in `snake_case`
- new `.vj` file names created with underscores by default
- shipping both `snake_case` and `camelCase` forever as equal-first-class public APIs
- examples/tutorials teaching `snake_case` as the canonical VJ style
- linter/style documentation that tells users VJ functions should be `snake_case`

## Compatibility policy

During migration, temporary aliases may exist only when all of the following are true:

- the alias has a tracked removal task
- the camelCase symbol is the documented canonical name
- examples, tutorials, and release docs use only camelCase
- GA blockers explicitly track the remaining alias count

Permanent dual-style coexistence is not the target.

## Gate policy

The GA candidate must satisfy all of the following:

- no documented VJ style guide contradicts camelCase-first naming
- no newly-added `.vj` file in launch scope uses underscore naming
- the GA standard-library surface exposed to users is camelCase-first
- examples and tutorials in the GA doc set are camelCase-first
- a machine-checkable naming gate exists for `.vj` files and public VJ declarations

## Implementation note

Repository implementation code in `C/C++` still follows [style-guide.md](style-guide.md). The language product surface does not.
