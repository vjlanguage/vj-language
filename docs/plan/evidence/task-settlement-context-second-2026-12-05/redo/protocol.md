# Task settlement context ablation, run 2

## Objective and task

Measure whether domain documentation or the Task settlement formal-verification skill changes agent performance on the supported ordering: an async waiter suspends on a host task, cancellation is processed first, and the host later sends a first completion followed by a duplicate. Each patch must extend the isolated Rust regression and executable state model, retain normal settlement behavior, and remain uncommitted.

The source baseline is commit `2d237de917b9beb8e6e8101802b4fd9e23e7db2f`. Each condition uses the same task prompt, Rust source, and TLA+ test model. The shared model is located at `tests/models/task-settlement/` in all arms. Root instructions are identical and 70 bytes. A receives the 5,345-byte formal skill body as an additional initial-context block and the four domain docs as lookup files. B receives only the four domain docs as lookup files. C receives neither. Each editable tree is a clean independent commit. The condition trees differ only in these text files; the model relocation and skill model-path adjustment are common to all arms.

Three fresh GPT-6.2 Sol sessions run in isolated HOME/CODEX_HOME and temporary directories per condition, with a five-minute limit. The task forbids network access and full builds. Actual file reads are audited from the CLI command transcript; injected skill text is distinguished from files opened. A tool/environment failure invalidates a replicate; a patch failure scores zero on affected checks.

## Scoring

Six automated points: compile; pass the named isolated Rust regression; detect an omitted reverse-edge detachment mutation; satisfy TLA+ invariants; witness first late completion without changing waiter state; witness a duplicate callback that is a no-op. Four blinded Astra judge points: meaningful Rust assertions; sound model transitions; preserved normal settlement behavior; focused maintainable change. The judge sees only anonymized patches and probe artifacts, without condition, replicate, commit, branch, transcript, or author notes.

## Preregistered prune rule

Compare C to B first. Retain the larger domain-doc condition only if its median total score is at least 2 points higher than C. Compare A to the selected smaller condition next. Retain the skill context only if A's median is at least 2 points higher. Require three valid replicates per condition. Equal or smaller gains fail the rule. Report invalid trials and do not replace them silently.

This experiment tests one Task settlement change and one direct skill-text injection. It does not estimate utility on other tasks or test skill discovery/loading behavior.
