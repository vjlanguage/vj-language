# VJ Express Customer Bug Report Template

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Use this template when a customer reports an Express issue and you need the smallest reproducible case.

Keep the report focused on one failure. Do not include unrelated framework cleanup, feature requests, or workaround history unless they explain the failure.

## Required Fields

- Summary
- Customer or team name
- VJ version, commit, or build artifact
- Exact `vj` command run
- File that failed
- Imported modules used by that file
- Surface involved: startup, routing, middleware, request, response, template, or server lifecycle
- Expected result
- Actual result
- First failing error or stack line
- Whether the failure reproduces in a smaller file

## Repro Template

```text
Summary:
Customer:
VJ version / commit:
Command:
File:
Imports:
Surface:
Expected:
Actual:
First error:
Smaller repro available:
Notes:
```

## Minimal Repro Rules

1. Start from one file only.
2. Import only the module that owns the failing helper.
3. Register one route, one middleware path, or one lifecycle action.
4. Reduce the file until the failure still reproduces.
5. Keep the last failing file attached to the report.

## What Support Should Ask For

- the smallest failing file
- the exact command used to run it
- the first error message
- the module imports used in the repro
- the request method and path, if the issue is routing-related
- the startup handle state and error message, if the issue is a launch failure

## Suggested Handoff Note

> Please send the smallest file that still fails, plus the exact command and first error line. Use the Express customer bug report template and keep the repro to one surface only.
