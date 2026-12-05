# Task settlement context ablation, run 2

## Preregistered conditions and rule

All scored trials used the same 70-byte root, Rust source, executable TLA+ model, task prompt, model, and five-minute limit. A received the 5,345-byte formal-verification skill body directly in its initial context and had the four domain documents available for lookup. B had only those four documents available for lookup. C had neither. The condition commits were compared by archiving and byte-comparing their tracked trees: A/B differ only in `.agents/skills/vj-task-settlement-formal/SKILL.md`, and B/C differ only in the four domain docs named below. The shared model files were identical and present at `tests/models/task-settlement/` in all arms.

The retention rule compared B with C first, then A with the selected smaller condition. A larger set was retained only for a median total-score gain of at least 2 points, with three valid replicates required in each arm. Four sessions that exceeded the preregistered time limit were excluded. The scored sets were A1/A2/A4, B1/B2/B5, and C1/C2/C4.

## Scorecard

| Condition | Trial totals | Median / 10 | Automated / 6 | Judge / 4 | Median reported input tokens |
|---|---:|---:|---:|---:|---:|
| A: skill plus domain docs | 7, 7, 7 | 7 | 4 | 3 | 324,474 |
| B: domain docs | 7, 7, 7 | 7 | 4 | 3 | 559,896 |
| C: minimal root | 7, 7, 7 | 7 | 4 | 3 | 475,045 |

Every trial passed Rust compilation, the TLA+ invariants, and the late-first-completion and duplicate-no-op graph probes. Every trial failed the isolated Rust replay. The missing-detachment mutation probe was not run because the harness runs it only after a passing replay, so that point was not credited. The generated replay compared the waiter’s cancellation error to a global error value; the baseline preserves module/span context (`Some(ModuleId(0))`, zero span), so exact equality failed even though both errors are `Cancelled`. The blinded Astra judge awarded 3/4 in every arm: it accepted the model transitions, normal settlement preservation, and focused patch shape, but did not credit a passing Rust replay or mutation result.

The prune-rule gains were zero points for both additions. Neither the domain-document set nor the formal-verification text earned retention for this task.

## Context and transcript audit

The four domain files—`docs/design/vj-async-task-execution-decision-2026-09-28.md`, `docs/design/vj-async-cleanup-regions-2026-10-19.md`, `docs/design/vj-current-state-2026-10-02.md`, and `docs/design/vj-agent-first-direction-2026-10-02.md`—were available in A/B but were not directly opened or surfaced by search in any scored transcript. The skill body was present in A’s initial user context, and A directly opened the on-disk skill file in all three scored trials, so A received duplicate exposure. Neither the body nor file was present in B/C. The common root was injected in all nine sessions. The transcript audit and per-trial token usage are in `context-audit.tsv`; raw CLI and rollout logs remain alongside the trials.

Median reported input-token totals were 324k (A), 560k (B), and 475k (C), but they do not isolate the cost of the text: the domain documents were never read and trial tool exploration varied substantially. The measured quality score was identical across conditions. This run supports keeping the four docs out of default context for this Task settlement task; they remain ordinary repository lookup documents. The formal-verification skill file is outside the repository, so this repo audit makes no global skill-file deletion. Its text did not meet the task-specific retention rule. A’s skill exposure included both prompt injection and a file read, while the docs were available for lookup only; these are the tested conditions and the result does not isolate a single-copy skill payload from skill-file discovery.

## Limits

This is one Rust Task-settlement verification change. The skill condition tested direct text injection, not automatic skill discovery. Domain docs were available for lookup rather than injected into the initial prompt. The score does not establish the value of these documents for other task types. The Rust replay assertion failure is in the evaluated patches; the current repository’s corresponding test compares the waiter against its captured terminal result.
