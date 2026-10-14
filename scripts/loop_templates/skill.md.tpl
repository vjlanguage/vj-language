---
name: {{skill_name}}
description: {{skill_description}}
---

# {{stage_name}} Loop Skill

Use this repo-local generated skill when running the `{{stage_name}}` long-task loop.

## Required docs

{{docs_block}}

## Queue order

{{queue_block}}

## Non-negotiable rules

{{rules_block}}

## Completion signal

When every checkbox in this stage queue is complete, emit exactly one standalone line:

`{{completion_signal}}`
