# VJ Runtime `Option` / `Result` cancellation and fatal-error contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the P3-01 evidence-gate slice — 2026-08-31

This slice fixes the outcome boundary used by the P3-01 evidence gate. A
successful operation is a canonical `Result::Ok`, an absent value is a
canonical `Option::None`, and a retryable caller-observed outcome is a
canonical `Result::Err`. A thrown fatal outcome remains a rejected Promise;
it is not silently converted into `Result::Err`. Task cancellation remains a
separate terminal Future state and is not represented as a successful value or
as a hidden retry.

The existing owner paths provide the distinctions directly: async VJ results
are carried through the Promise value, thrown values settle the Promise as a
rejection, and `task.cancel` performs the one-way pending-to-cancelled Future
transition. The cancellation path drains its transport without allowing a
later owner-pump callback to overwrite the terminal state.

`tests/misc/testStdResultCancellationFatalContract.vj` exercises all five
outcomes in one source-backed flow. The focused checker also runs the existing
invalid async Result-payload fixture through VM and native compilation, so an
invalid concrete `Result<int,string>` constructor remains a negative row.
The checker must pass both the VM execution and the separately built native
executable lanes before this slice is recorded as closed.

This closes only the P3-01 cancellation/fatal-error evidence slice. Broader
P3-01 aggregation and later runtime ownership, event-loop, and release gates
remain separate tasks.
