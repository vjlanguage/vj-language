# WF6-M14 Focused Batch Evidence — 2026-08-16

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Scope

This record covers the first quantified batch of `WF6-M14` (VM/native
fixture parity). It is a bounded batch and does not close the full M14 cell.

The comparison contract is:

- positive fixtures must run successfully in the VM and native executable;
- required terminal observables must appear on both paths;
- negative fixtures must be rejected by both paths;
- the owning diagnostic text must appear on both paths;
- temporary native outputs must be isolated and removed after the run.

Parallel and race activity ordering is not compared byte-for-byte. Those
controls intentionally permit scheduler-dependent event order and already-
started loser effects. Terminal success/failure and diagnostic ownership are
the stable parity contract for this batch.

## Batch result

Before executing a parity batch, the denominator inventory passed:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py
m14_source_owner_groups=695
m14_positive_owner_groups=685
m14_negative_owner_groups=431
m14_direct_lsp_owner_groups=683
m14_reconciled_one_sided_groups=27
m14_unresolved_owner_groups=0
```

Positive and negative counts overlap where one owner group has both a valid
and an invalid boundary. The M14 source-owner denominator is therefore `695`,
not the sum of those two categories.

| Case type | Fixtures | VM/native result | Evidence |
| --- | ---: | --- | --- |
| Positive terminal cases | 2 | 2/2 passed | `workflowComposition.vj`, `workflowChoose.vj` |
| Negative diagnostic cases | 2 | 2/2 passed | dynamic-schema member/index invalid fixtures |
| Total | 4 | **4/4 passed** | focused gate is green |

The focused gate is:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_terminal_parity.py $VJ_ARTIFACT_ROOT/bin/vj
workflow VM/native terminal parity: PASS (2 positive terminal cases, 2 negative diagnostic cases)
```

The next focused batch added two positive and two negative control owners:

| Case type | Fixtures | VM/native result | Evidence |
| --- | ---: | --- | --- |
| Positive terminal cases | 2 | 2/2 passed | `workflowControls.vj`, `workflowChooseActivityResultEvaluator.vj` |
| Negative diagnostic cases | 2 | 2/2 passed | `workflowChooseInvalid.vj`, `workflowFanoutInputInvalid.vj` |
| Batch B02 total | 4 | **4/4 passed** | reliability/branching/fan-out boundary |

The gate now reports:

```text
workflow VM/native terminal parity: PASS (4 positive terminal cases, 4 negative diagnostic cases)
```

Together with B01, the executed M14 slice is `8/8` selected fixture cases;
the owner-group denominator remains `695` because positive and negative
fixtures can share one normalized owner.

## Host-backed supporting gates

Several accepted Workflow fixtures require host callbacks and therefore
cannot be treated as standalone CLI terminal cases. Their real owner paths
were verified separately on macOS arm64:

```text
zig build test-workflow-source-vm-host --summary all
Build Summary: 12/12 steps succeeded

zig build test-workflow-native-adapter --summary all
Build Summary: 12/12 steps succeeded
```

These are supporting VM and native owner gates. They are not counted as
additional M14 pairwise cases until the same fixture identity and terminal
state are explicitly joined in a parity record.

## Source-host contract batch B03

The existing source-host scripts and VM source-host targets were run for five
reliability controls. Each pair used the same `release` control shape and
required a successful terminal result:

| Control | Native source-host | VM source-host |
| --- | --- | --- |
| retry | `test_workflow_retry_source_native.sh` PASS | `test-workflow-source-vm-retry` 12/12 PASS |
| timeout/wait | `test_workflow_timeout_source_native.sh` PASS | `test-workflow-source-vm-timeout` 12/12 PASS |
| once | `test_workflow_once_source_native.sh` PASS | `test-workflow-source-vm-once` 12/12 PASS |
| cancel | `test_workflow_cancel_source_native.sh` PASS | `test-workflow-source-vm-cancel` 12/12 PASS |
| compensation | `test_workflow_compensation_source_native.sh` PASS | `test-workflow-source-vm-compensation` 12/12 PASS |

Batch B03 therefore closes `5/5` selected source-host contract pairs. The
VM tests contain additional variants beyond the fixture's `release` body;
those variants remain separate evidence and are not silently folded into the
pair count.

The same gate is wired into the build graph as:

```text
zig build test-workflow-vm-native-terminal-parity --summary all
Build Summary: 9/9 steps succeeded
```

The build graph now ensures the installed `vj` artifact exists before the
parity script runs and requires the denominator inventory to pass first.

## Nested reliability batch B04

The next bounded M14 slice covered the three retry interaction variants that
were not represented by B03's single-control pairs:

| Variant | Native source-host | VM/source evidence |
| --- | --- | --- |
| retry × once | `test_workflow_retry_once_source_native.sh` PASS | `test-workflow-source-vm-retry-once` 12/12 PASS |
| retry × timeout/suspension | `test_workflow_retry_timeout_suspension_native.sh` PASS | included in the existing retry-timeout VM snapshot gate |
| retry × compensation | `test_workflow_retry_compensation_native.sh` PASS | `test-workflow-source-vm-retry-compensation` 12/12 PASS |

The retry/once pair now records and loads the void `once` result on the
duplicate path. The state store accepts a zero-length opaque payload as an
empty BLOB, so the fail-closed rule remains intact without replaying the
external `record` Activity. Both adapters observe `record` once and
`unstable` twice; the idempotency audit contains CLAIMED, RESULT_SAVED, and
DUPLICATE_REJECTED transitions.

The bounded B04 slice therefore closes `3/3` selected interaction variants.
It does not promote M14: the frozen owner denominator is still `695` source
owner groups, and unselected owner groups remain to be processed.

## Local-control parity batch B05

B05 added local-Activity and compensation controls that can execute through
the standalone generated native path without an external host callback:

| Case type | Fixtures | VM/native result |
| --- | --- | ---: |
| Positive terminal cases | `workflowChooseNamespacedDecision.vj`, `workflowChooseEvaluatorArguments.vj`, `workflowCompensationExecution.vj` | 3/3 |
| Negative diagnostic case | `workflowCompensationExecutionInvalid.vj` | 1/1 |

The positive cases preserve successful terminal state and the observable
`println` values (`1`, `3`) where the fixture defines them. The negative case
is rejected in both paths with the owning `Workflow entry 'release' cannot be
lowered` diagnostic. The parity gate now reports `7` positive and `5`
negative cases, and the named build target passes `9/9` steps.

B05 closes `4/4` selected cases. It remains a bounded slice of M14; the
`695` source-owner denominator and the requirement to process every owner
group are unchanged.

## Local expression and aggregate batch B06

B06 added seven standalone local/native-compatible positive owners:

| Owner family | Fixtures | VM/native result |
| --- | --- | ---: |
| Imported evaluator decision | `workflowChooseImportedEvaluatorArguments.vj` | 1/1 |
| Integer comparison Activity arguments | `workflowIntegerGreaterEqualWithActivity.vj`, `workflowIntegerGreaterThanWithActivity.vj`, `workflowIntegerLessEqualWithActivity.vj`, `workflowIntegerLessThanWithActivity.vj` | 4/4 |
| Local aggregate Activity arguments | `workflowArrayAggregateWithActivityArgumentLocal.vj`, `workflowStaticAggregateWithActivityArgumentLocal.vj` | 2/2 |

The focused gate now reports `14` positive and `5` negative cases. The named
build target remains green at `9/9` steps, and the owner inventory remains
`695` source groups with `0` unresolved mappings.

B06 closes `7/7` selected cases. During the bounded probe,
`workflowTupleAggregateWithActivityArgumentLocal.vj` was deliberately not
added to this standalone gate because its later `output`, `publish`, and
`artifact` sinks require host callbacks. Its tuple Activity argument belongs
to the host-backed data-sink parity batch, not this CLI-only gate.

## Host-backed tuple aggregate batch B07

B07 joined the canonical tuple aggregate Activity-and-sink source shape on
both host paths:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowTupleAggregateWithActivityArgument.vj` | `test-workflow-source-vm-tuple-aggregate-activity-argument` 12/12 PASS | `test_workflow_tuple_aggregate_activity_argument_native.sh` PASS |

Both adapters observed the canonical tuple JSON `[42,"ready",[true]]` at the
external Activity boundary and at all three data sinks (`output`, `publish`,
and `artifact`). A stale target-matched native archive initially reported an
operation-kind mismatch; rebuilding the normal `zig build` native library
restored the ABI alignment, after which the host gate passed. The fixture
test now uses the named VM target and the existing target-matched native host
script, so the recovery is reproducible rather than a manual artifact swap.

B07 closes `1/1` selected host-backed owner. The M14 denominator remains `695`
source-owner groups and still requires broader owner processing.

## Host-backed static-struct sink batch B08

B08 joined the same canonical static-struct result-sink fixture through its
source-backed VM and generated-native host paths:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowStaticStructResultSinks.vj` | `test-workflow-source-vm-static-struct-result-sinks` 12/12 PASS | `test_workflow_static_struct_result_sinks_native.sh` PASS |

The VM and native hosts agree on the typed struct result reaching `output`,
`publish`, and `artifact`, including the negative/shape checks owned by the
fixture. B08 closes `1/1` selected host-backed owner; the global M14 source
owner denominator remains `695`.

## Host-backed imported generic aggregate batch B09

B09 joined the imported generic runtime aggregate sink through both existing
owner paths:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericRuntimeAggregateSink.vj` | `test-workflow-source-vm-imported-generic-runtime-aggregate-sink` 12/12 PASS | `test_workflow_imported_generic_runtime_aggregate_sink_native.sh` PASS |

The entry module and its imported schema helper were folded identically for
the two executions. The host checks the runtime aggregate value at each
declared sink and both paths reach the succeeded terminal state. B09 closes
`1/1` selected host-backed owner; M14 remains measured against the unchanged
`695` source-owner denominator.

## Host-backed imported generic aggregate Activity batch B10

B10 extends the imported generic aggregate coverage to the Activity argument
boundary, rather than only the declared data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAggregateActivityArgument.vj` | `test-workflow-source-vm-imported-generic-aggregate-activity-argument` 12/12 PASS | `test_workflow_imported_generic_aggregate_activity_argument_native.sh` PASS |

Both hosts observe the imported generic aggregate after module folding at the
external Activity boundary and reach the same succeeded terminal state. This
keeps the source, VM, and generated-native owner paths aligned for the
imported generic Activity-argument family. B10 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported generic aggregate `with` batch B11

B11 covers the imported generic aggregate passed through the `with` Activity
argument form:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAggregateWithActivityArgument.vj` | `test-workflow-source-vm-imported-generic-aggregate-with-activity-argument` 12/12 PASS | `test_workflow_imported_generic_aggregate_with_activity_argument_native.sh` PASS |

The imported generic aggregate is folded and transported identically through
the `with` Activity argument on both hosts, and both executions reach the
succeeded terminal state. B11 closes `1/1` selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Host-backed imported generic dynamic-schema Activity batch B12

B12 covers dynamic projection from an imported generic schema into an
Activity argument:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericSchemaDynamicActivityArgument.vj` | `test-workflow-source-vm-imported-generic-schema-dynamic-activity-argument` 12/12 PASS | `test_workflow_imported_generic_schema_dynamic_activity_argument_native.sh` PASS |

The imported generic schema is folded on both paths, and its dynamic
field/index projection reaches the external Activity with the same value and
succeeded terminal state. B12 closes `1/1` selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Host-backed imported nullable generic input batch B13

B13 covers an imported nullable generic input transported into an Activity
argument:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedNullableGenericInputActivityArgument.vj` | `test-workflow-source-vm-imported-nullable-generic-input-activity-argument` 12/12 PASS | `test_workflow_imported_nullable_generic_input_activity_argument_native.sh` PASS |

Both hosts preserve the imported nullable generic input at the external
Activity boundary and reach the same succeeded terminal state. B13 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported generic input-member batch B14

B14 covers a member projection from an imported generic workflow input into
an Activity argument:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputMemberActivityArgument.vj` | `test-workflow-source-vm-imported-generic-input-member-activity-argument` 12/12 PASS | `test_workflow_imported_generic_input_member_activity_native.sh` PASS |

The imported generic input member reaches the external Activity with the same
value on both execution paths, and both hosts reach the succeeded terminal
state. B14 closes `1/1` selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Host-backed imported nullable generic input-member batch B15

B15 covers a member projection from an imported nullable generic workflow
input into an Activity argument:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedNullableGenericInputMemberActivityArgument.vj` | `test-workflow-source-vm-imported-nullable-generic-input-member-activity-argument` 12/12 PASS | `test_workflow_imported_nullable_generic_input_member_activity_native.sh` PASS |

Both hosts preserve the nullable imported input member at the external
Activity boundary and reach the same succeeded terminal state. B15 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported generic input index-suffix batch B16

B16 covers a dynamic integer index followed by a static member suffix from an
imported generic workflow input:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputIndexSuffixActivityArgument.vj` | `test-workflow-source-vm-imported-generic-input-index-suffix-activity-argument` 12/12 PASS | `test_workflow_imported_generic_input_index_suffix_activity_native.sh` PASS |

The VM/native failure exposed a shared runtime defect: dynamic input
materialization classified the final projection using the root input type
instead of the projected `member_type_name`. The root fix in commit
`98682a832` now materializes `payload.history[position].id` as the declared
`int`; both hosts invoke the external Activity with `43` and reach the
succeeded terminal state. B16 closes `1/1` selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Host-backed imported generic input index aggregate batch B17

B17 is the sibling regression for the B16 dynamic input projection fix, with
the indexed aggregate flowing to multiple data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputIndexAggregateDataFlow.vj` | `test-workflow-source-vm-imported-generic-input-index-aggregate-data-flow` 12/12 PASS | `test_workflow_imported_generic_input_index_aggregate_data_flow_native.sh` PASS |

The indexed imported aggregate reaches the Activity and the `output`,
`publish`, and `artifact` sinks consistently on both hosts. This confirms the
member-type projection fix across both Activity and data-sink terminals. B17
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed imported generic input key aggregate batch B18

B18 covers a dynamic string-key projection from an imported generic input with
the resulting aggregate flowing to multiple data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputKeyAggregateDataFlow.vj` | `test-workflow-source-vm-imported-generic-input-key-aggregate-data-flow` 12/12 PASS | `test_workflow_imported_generic_input_key_aggregate_data_flow_native.sh` PASS |

The dynamic key selector reaches the Activity and the `output`, `publish`,
and `artifact` sinks consistently on both hosts. B18 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported generic input Activity batch B19

B19 covers the direct imported generic input Activity argument path, providing
the non-projected baseline for the dynamic member/key/index slices:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputActivityArgument.vj` | `test-workflow-source-vm-imported-generic-input-activity-argument` 12/12 PASS | `test_workflow_imported_generic_input_activity_argument_native.sh` PASS |

The imported generic input reaches the external Activity with matching type
and terminal state on both hosts. B19 closes `1/1` selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed imported generic input key-suffix batch B20

B20 covers a dynamic string-key projection followed by a static member suffix
from an imported generic input, with the result transported to the workflow
data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputKeySuffixDataFlow.vj` | `test-workflow-source-vm-imported-generic-input-key-suffix-data-flow` 12/12 PASS | `test_workflow_imported_generic_input_key_suffix_data_flow_native.sh` PASS |

Both hosts preserve the key-plus-suffix projection and reach the same Activity
and data-sink terminal states. B20 closes `1/1` selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed imported generic schema index-suffix Activity batch B21

B21 extends dynamic integer index-plus-suffix coverage to an imported generic
schema helper:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericSchemaIndexSuffixActivityArgument.vj` | `test-workflow-source-vm-imported-generic-schema-index-suffix-activity-argument` 12/12 PASS | `test_workflow_imported_generic_schema_index_suffix_activity_argument_native.sh` PASS |

The imported schema is folded identically and the indexed suffix reaches the
external Activity with the same value and succeeded terminal state on both
hosts. B21 closes `1/1` selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Host-backed imported generic object-schema key-suffix batch B22

B22 covers a dynamic string-key plus static suffix projection through an
imported generic object schema:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericObjectSchemaKeySuffixActivityArgument.vj` | `test-workflow-source-vm-imported-generic-object-schema-key-suffix-activity-argument` 12/12 PASS | `test_workflow_imported_generic_object_schema_key_suffix_activity_argument_native.sh` PASS |

The object-schema projection reaches the external Activity with matching
value and succeeded terminal state on both hosts. B22 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported generic object-schema key-suffix result sinks B23

B23 covers the same imported object-schema key-plus-suffix projection at the
result-sink boundary:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericObjectSchemaKeySuffixResultSinks.vj` | `test-workflow-source-vm-imported-generic-object-schema-key-suffix-result-sinks` 12/12 PASS | `test_workflow_imported_generic_object_schema_key_suffix_result_sinks_native.sh` PASS |

Both hosts preserve the projected result through the `output`, `publish`, and
`artifact` sinks and reach the same succeeded terminal state. B23 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported generic schema dynamic result-sinks batch B24

B24 covers dynamic projection from an imported generic schema result into the
workflow data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericSchemaDynamicResultSinks.vj` | `test-workflow-source-vm-imported-generic-schema-dynamic-result-sinks` 12/12 PASS | `test_workflow_imported_generic_schema_dynamic_result_sinks_native.sh` PASS |

The dynamic result projection reaches `output`, `publish`, and `artifact`
with matching values and succeeded terminal state on both hosts. B24 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported generic schema index-suffix result-sinks batch B25

B25 covers dynamic integer index-plus-suffix projection from an imported
generic schema result into the workflow data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericSchemaIndexSuffixResultSinks.vj` | `test-workflow-source-vm-imported-generic-schema-index-suffix-result-sinks` 12/12 PASS | `test_workflow_imported_generic_schema_index_suffix_result_sinks_native.sh` PASS |

Both hosts preserve the indexed suffix projection through `output`,
`publish`, and `artifact` and reach the same succeeded terminal state. B25
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed imported recursive-nullable generic Activity batch B26

B26 covers an imported recursive nullable generic value passed to an external
Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedRecursiveNullableGenericActivityArgument.vj` | `test-workflow-source-vm-imported-recursive-nullable-generic-activity-argument` 12/12 PASS | `test_workflow_imported_recursive_nullable_generic_activity_argument_native.sh` PASS |

The recursive nullable schema is folded identically and the Activity argument
reaches the same value and succeeded terminal state on both hosts. B26 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported recursive-nullable generic result-sinks batch B27

B27 covers an imported recursive nullable generic result projected into the
workflow data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedRecursiveNullableGenericSchemaResultSinks.vj` | `test-workflow-source-vm-imported-recursive-nullable-generic-schema-result-sinks` 12/12 PASS | `test_workflow_imported_recursive_nullable_generic_schema_result_sinks_native.sh` PASS |

Both hosts preserve the recursive nullable result through `output`,
`publish`, and `artifact` and reach the same succeeded terminal state. B27
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed dynamic recursive-nullable generic result-sinks batch B28

B28 covers dynamic projection from a recursive nullable generic schema result
into the workflow data sinks without an imported helper module:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicRecursiveNullableGenericSchemaResultSinks.vj` | `test-workflow-source-vm-dynamic-recursive-nullable-generic-schema-result-sinks` 12/12 PASS | `test_workflow_dynamic_recursive_nullable_generic_schema_result_sinks_native.sh` PASS |

Both hosts preserve the recursive nullable projection through `output`,
`publish`, and `artifact` and reach the same succeeded terminal state. B28
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed dynamic recursive generic result-sinks batch B29

B29 covers dynamic projection from a non-nullable recursive generic schema
result into the workflow data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicRecursiveGenericSchemaResultSinks.vj` | `test-workflow-source-vm-dynamic-recursive-generic-schema-result-sinks` 12/12 PASS | `test_workflow_dynamic_recursive_generic_schema_result_sinks_native.sh` PASS |

Both hosts preserve the recursive generic projection through `output`,
`publish`, and `artifact` and reach the same succeeded terminal state. B29
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed dynamic generic schema index-suffix result-sinks batch B30

B30 covers dynamic integer index-plus-suffix projection from a non-imported
generic schema result into the workflow data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexSuffixResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-suffix-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_suffix_result_sinks_native.sh` PASS |

Both hosts preserve the indexed suffix projection through `output`,
`publish`, and `artifact` and reach the same succeeded terminal state. B30
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed dynamic generic schema key-suffix result-sinks batch B31

B31 covers dynamic string-key plus static suffix projection from a generic
schema result into the workflow data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaKeySuffixResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-key-suffix-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_key_suffix_result_sinks_native.sh` PASS |

Both hosts preserve the key-plus-suffix projection through `output`,
`publish`, and `artifact` and reach the same succeeded terminal state. B31
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed dynamic generic schema key result-sinks batch B32

B32 covers dynamic string-key projection from a generic schema result into the
workflow data sinks without a suffix segment:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaKeyResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-key-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_key_result_sinks_native.sh` PASS |

Both hosts preserve the key projection through `output`, `publish`, and
`artifact` and reach the same succeeded terminal state. B32 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic generic schema index-key-suffix result-sinks batch B33

B33 covers a multi-selector projection—dynamic integer index, dynamic string
key, then static suffix—from a generic schema result into the workflow data
sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexKeySuffixResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-key-suffix-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_key_suffix_result_sinks_native.sh` PASS |

Both hosts preserve the complete selector chain through `output`, `publish`,
and `artifact` and reach the same succeeded terminal state. B33 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic generic schema key-suffix Activity batch B34

B34 covers dynamic string-key plus static suffix projection from a generic
schema input into an external Activity argument:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaKeySuffixActivityArgument.vj` | `test-workflow-source-vm-dynamic-generic-schema-key-suffix-activity-argument` 12/12 PASS | `test_workflow_dynamic_generic_schema_key_suffix_activity_argument_native.sh` PASS |

Both hosts preserve the key-plus-suffix projection at the Activity boundary
and reach the same succeeded terminal state. B34 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed dynamic generic schema index-suffix Activity batch B35

B35 covers dynamic integer index plus static suffix projection from a generic
schema input into an external Activity argument:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexSuffixActivityArgument.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-suffix-activity-argument` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_suffix_activity_argument_native.sh` PASS |

Both hosts preserve the indexed suffix projection at the Activity boundary
and reach the same succeeded terminal state. B35 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed dynamic generic schema key Activity batch B36

B36 covers dynamic string-key projection from a generic schema input into an
external Activity argument without a suffix segment:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaKeyActivityArgument.vj` | `test-workflow-source-vm-dynamic-generic-schema-key-activity-argument` 12/12 PASS | `test_workflow_dynamic_generic_schema_key_activity_argument_native.sh` PASS |

Both hosts preserve the key projection at the Activity boundary and reach the
same succeeded terminal state. B36 closes `1/1` selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed dynamic generic schema index Activity batch B37

B37 covers dynamic integer-index projection from a generic schema input into
an external Activity argument without a suffix segment:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexActivityArgument.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-activity-argument` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_activity_argument_native.sh` PASS |

Both hosts preserve the index projection at the Activity boundary and reach
the same succeeded terminal state. B37 closes `1/1` selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed imported generic alias schema literal Activity batch B38

B38 covers an imported generic alias schema literal passed into an external
Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAliasSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-imported-generic-alias-schema-literal-activity` 12/12 PASS | `test_workflow_imported_generic_alias_schema_literal_activity_native.sh` PASS |

Both hosts fold the imported alias schema identically and reach the same
Activity value and succeeded terminal state. B38 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported generic alias default Activity batch B39

B39 covers the imported generic alias default-schema literal Activity path:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAliasDefaultSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-imported-generic-alias-default-activity` 12/12 PASS | `test_workflow_imported_generic_alias_default_activity_native.sh` PASS |

Both hosts resolve the alias default identically and reach the same Activity
value and succeeded terminal state. B39 closes `1/1` selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed generic alias schema helper output batch B40

B40 covers a generic alias schema helper result reaching the `output` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericAliasSchemaHelperOutput.vj` | `test-workflow-source-vm-generic-alias-schema-helper-output` 12/12 PASS | `test_workflow_generic_alias_schema_helper_output_native.sh` PASS |

Both hosts preserve the alias-helper result at the output boundary and reach
the same succeeded terminal state. B40 closes `1/1` selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed generic alias schema helper publish batch B41

B41 covers a generic alias schema helper result reaching the `publish` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericAliasSchemaHelperPublish.vj` | `test-workflow-source-vm-generic-alias-schema-helper-publish` 12/12 PASS | `test_workflow_generic_alias_schema_helper_publish_native.sh` PASS |

Both hosts preserve the alias-helper result at the publish boundary and reach
the same succeeded terminal state. B41 closes `1/1` selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed generic alias schema helper artifact batch B42

B42 covers a generic alias schema helper result reaching the `artifact` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericAliasSchemaHelperArtifact.vj` | `test-workflow-source-vm-generic-alias-schema-helper-artifact` 12/12 PASS | `test_workflow_generic_alias_schema_helper_artifact_native.sh` PASS |

Both hosts preserve the alias-helper result at the artifact boundary and
reach the same succeeded terminal state. B42 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed generic alias schema helper Activity batch B43

B43 covers a generic alias schema helper result passed through the `with`
Activity argument path:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericAliasSchemaHelperWithActivity.vj` | `test-workflow-source-vm-generic-alias-schema-helper-with-activity` 12/12 PASS | `test_workflow_generic_alias_schema_helper_with_activity_native.sh` PASS |

Both hosts preserve the alias-helper value at the external Activity boundary
and reach the same succeeded terminal state. B43 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed generic alias schema input Activity batch B44

B44 covers a generic alias schema input transported through the `with`
Activity argument path:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericAliasSchemaInputWithActivity.vj` | `test-workflow-source-vm-generic-alias-schema-input-with-activity` 12/12 PASS | `test_workflow_generic_alias_schema_input_with_activity_native.sh` PASS |

Both hosts preserve the alias input value at the external Activity boundary
and reach the same succeeded terminal state. B44 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed generic alias schema literal Activity batch B45

B45 covers a non-imported generic alias schema literal passed into an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericAliasSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-generic-alias-schema-literal-activity` 12/12 PASS | `test_workflow_generic_alias_schema_literal_activity_native.sh` PASS |

Both hosts lower the alias schema literal identically and reach the same
Activity value and succeeded terminal state. B45 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported generic alias input output batch B46

B46 covers an imported generic alias input reaching the `output` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAliasInputOutput.vj` | `test-workflow-source-vm-imported-generic-alias-input-output` 12/12 PASS | `test_workflow_imported_generic_alias_input_output_native.sh` PASS |

Both hosts preserve the imported alias input at the output boundary and reach
the same succeeded terminal state. B46 closes `1/1` selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed imported generic alias input publish batch B47

B47 covers an imported generic alias input reaching the `publish` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAliasInputPublish.vj` | `test-workflow-source-vm-imported-generic-alias-input-publish` 12/12 PASS | `test_workflow_imported_generic_alias_input_publish_native.sh` PASS |

Both hosts preserve the imported alias input at the publish boundary and reach
the same succeeded terminal state. B47 closes `1/1` selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed imported generic alias input artifact batch B48

B48 covers an imported generic alias input reaching the `artifact` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAliasInputArtifact.vj` | `test-workflow-source-vm-imported-generic-alias-input-artifact` 12/12 PASS | `test_workflow_imported_generic_alias_input_artifact_native.sh` PASS |

Both hosts preserve the imported alias input at the artifact boundary and
reach the same succeeded terminal state. B48 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed float static literal Activity batch B49

B49 covers a float static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowFloatStaticLiteralWithActivity.vj` | `test-workflow-source-vm-float-static-literal-with-activity` 12/12 PASS | `test_workflow_float_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the float literal and reach the same succeeded Activity
terminal state. B49 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed fixed-array static literal Activity batch B50

B50 covers a fixed-array static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowFixedArrayStaticLiteralWithActivity.vj` | `test-workflow-source-vm-fixed-array-static-literal-with-activity` 12/12 PASS | `test_workflow_fixed_array_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the fixed-array literal and reach the same succeeded
Activity terminal state. B50 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed boolean static literal Activity batch B51

B51 covers a boolean static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowBooleanStaticLiteralWithActivity.vj` | `test-workflow-source-vm-boolean-static-literal-with-activity` 12/12 PASS | `test_workflow_boolean_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the boolean literal and reach the same succeeded Activity
terminal state. B51 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed string static literal Activity batch B52

B52 covers a string static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowStringStaticLiteralWithActivity.vj` | `test-workflow-source-vm-string-static-literal-with-activity` 12/12 PASS | `test_workflow_string_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the string literal and reach the same succeeded Activity
terminal state. B52 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed null static literal Activity batch B53

B53 covers a null static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullStaticLiteralWithActivity.vj` | `test-workflow-source-vm-null-static-literal-with-activity` 12/12 PASS | `test_workflow_null_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the null literal and reach the same succeeded Activity
terminal state. B53 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed nullable scalar static literal Activity batch B54

B54 covers a nullable scalar static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableScalarStaticLiteralWithActivity.vj` | `test-workflow-source-vm-nullable-scalar-static-literal-with-activity` 12/12 PASS | `test_workflow_nullable_scalar_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the nullable scalar literal and reach the same succeeded
Activity terminal state. B54 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed nullable object static literal Activity batch B55

B55 covers a nullable object static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableObjectStaticLiteralWithActivity.vj` | `test-workflow-source-vm-nullable-object-static-literal-with-activity` 12/12 PASS | `test_workflow_nullable_object_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the nullable object literal and reach the same succeeded
Activity terminal state. B55 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed any-array static literal Activity batch B56

B56 covers an `[any]` array static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowAnyArrayStaticLiteralWithActivity.vj` | `test-workflow-source-vm-any-array-static-literal-with-activity` 12/12 PASS | `test_workflow_any_array_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the `[any]` array literal and reach the same succeeded
Activity terminal state. B56 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed nullable-array static literal Activity batch B57

B57 covers a nullable array static literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableArrayStaticLiteralWithActivity.vj` | `test-workflow-source-vm-nullable-array-static-literal-with-activity` 12/12 PASS | `test_workflow_nullable_array_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the nullable array literal and reach the same succeeded
Activity terminal state. B57 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed recursive generic Activity batch B58

B58 covers a recursive generic value passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowRecursiveGenericActivityArgument.vj` | `test-workflow-source-vm-recursive-generic-activity` 12/12 PASS | `test_workflow_recursive_generic_activity_native.sh` PASS |

Both hosts preserve the recursive generic value and reach the same succeeded
Activity terminal state. B58 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed dynamic result Activity argument batch B59

B59 covers a dynamic schema-result projection passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicSchemaResultIndexMemberKeyActivityArgument.vj` | `test-workflow-source-vm-dynamic-result-activity-argument` 12/12 PASS | `test_workflow_dynamic_result_activity_argument_native.sh` PASS |

Both hosts preserve the dynamic result projection at the Activity argument
boundary and reach the same succeeded terminal state. B59 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic result expression batch B60

B60 covers a dynamic schema-result expression in the workflow execution path:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicSchemaResultExpression.vj` | `test-workflow-source-vm-dynamic-result-expression` 12/12 PASS | `test_workflow_dynamic_result_expression_native.sh` PASS |

Both hosts preserve the dynamic result expression and reach the same succeeded
terminal state. B60 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed dynamic result multi-index expression batch B61

B61 covers a dynamic schema-result expression with multiple indexes:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicSchemaResultIndexesExpression.vj` | `test-workflow-source-vm-dynamic-result-multi-index-expression` 12/12 PASS | `test_workflow_dynamic_result_indexes_expression_native.sh` PASS |

Both hosts preserve the multi-index result expression and reach the same
succeeded terminal state. B61 closes `1/1` selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed dynamic result key-indexes Activity argument batch B62

B62 covers a dynamic schema-result key/index/index projection passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicSchemaResultKeyIndexesActivityArgument.vj` | `test-workflow-source-vm-dynamic-result-key-indexes-activity-argument` 12/12 PASS | `test_workflow_dynamic_result_key_indexes_activity_argument_native.sh` PASS |

Both hosts preserve the key-index-index projection at the Activity argument
boundary and reach the same succeeded terminal state. B62 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic result key-indexes sink batch B63

B63 covers a dynamic schema-result key/index/index projection across the
`output`, `publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicSchemaResultKeyIndexes.vj` | `test-workflow-source-vm-dynamic-result-key-indexes-sinks` 12/12 PASS | `test_workflow_dynamic_result_key_indexes_native.sh` PASS |

Both hosts preserve the key-index-index projection at all three sink
boundaries and reach the same succeeded terminal state. B63 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic nullable generic Activity batch B64

B64 covers a dynamic projection with a nullable generic result passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicNullableGenericActivityArgument.vj` | `test-workflow-source-vm-dynamic-nullable-generic-activity-argument` 12/12 PASS | `test_workflow_dynamic_nullable_generic_activity_argument_native.sh` PASS |

Both hosts preserve the nullable generic projection at the Activity argument
boundary and reach the same succeeded terminal state. B64 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic recursive Activity batch B65

B65 covers a dynamic projection with a recursive result passed to an external
Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicRecursiveActivityArgument.vj` | `test-workflow-source-vm-dynamic-recursive-activity-argument` 12/12 PASS | `test_workflow_dynamic_recursive_activity_argument_native.sh` PASS |

Both hosts preserve the recursive projection at the Activity argument
boundary and reach the same succeeded terminal state. B65 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic recursive nullable generic Activity batch B66

B66 covers a dynamic projection with a recursive nullable generic result passed
to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicRecursiveNullableGenericActivityArgument.vj` | `test-workflow-source-vm-dynamic-recursive-nullable-generic-activity-argument` 12/12 PASS | `test_workflow_dynamic_recursive_nullable_generic_activity_argument_native.sh` PASS |

Both hosts preserve the recursive nullable generic projection at the Activity
argument boundary and reach the same succeeded terminal state. B66 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed recursive nullable generic returning Activity batch B67

B67 covers an Activity returning a recursive nullable generic value:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowRecursiveNullableGenericReturningActivity.vj` | `test-workflow-source-vm-recursive-nullable-generic-returning-activity` 12/12 PASS | `test_workflow_recursive_nullable_generic_returning_activity_native.sh` PASS |

Both hosts preserve the recursive nullable generic Activity result and reach
the same succeeded terminal state. B67 closes `1/1` selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed recursive nullable generic returning Activity publish batch B68

B68 covers a recursive nullable generic Activity result transported to the
`publish` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowRecursiveNullableGenericReturningActivityPublish.vj` | `test-workflow-source-vm-recursive-nullable-generic-returning-activity-publish` 12/12 PASS | `test_workflow_recursive_nullable_generic_returning_activity_publish_native.sh` PASS |

Both hosts preserve the recursive nullable generic result at the publish
boundary and reach the same succeeded terminal state. B68 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed recursive nullable generic returning Activity artifact batch B69

B69 covers a recursive nullable generic Activity result transported to the
`artifact` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowRecursiveNullableGenericReturningActivityArtifact.vj` | `test-workflow-source-vm-recursive-nullable-generic-returning-activity-artifact` 12/12 PASS | `test_workflow_recursive_nullable_generic_returning_activity_artifact_native.sh` PASS |

Both hosts preserve the recursive nullable generic result at the artifact
boundary and reach the same succeeded terminal state. B69 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic generic schema key Activity batch B70

B70 covers a dynamic key projection from a generic schema passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaKeyActivityArgument.vj` | `test-workflow-source-vm-dynamic-generic-schema-key-activity-argument` 12/12 PASS | `test_workflow_dynamic_generic_schema_key_activity_argument_native.sh` PASS |

Both hosts preserve the generic-schema key projection at the Activity
argument boundary and reach the same succeeded terminal state. B70 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed dynamic generic schema key result sinks batch B71

B71 covers a dynamic key projection from a generic schema across the `output`,
`publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaKeyResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-key-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_key_result_sinks_native.sh` PASS |

Both hosts preserve the generic-schema key projection at all three sink
boundaries and reach the same succeeded terminal state. B71 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic generic schema index result sinks batch B72

B72 covers a dynamic index projection from a generic schema across the
`output`, `publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_result_sinks_native.sh` PASS |

Both hosts preserve the generic-schema index projection at all three sink
boundaries and reach the same succeeded terminal state. B72 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic generic schema index Activity batch B73

B73 covers a dynamic index projection from a generic schema passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexActivityArgument.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-activity-argument` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_activity_argument_native.sh` PASS |

Both hosts preserve the generic-schema index projection at the Activity
argument boundary and reach the same succeeded terminal state. B73 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed dynamic generic schema key-suffix Activity batch B74

B74 covers a dynamic key projection with a static member suffix passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaKeySuffixActivityArgument.vj` | `test-workflow-source-vm-dynamic-generic-schema-key-suffix-activity-argument` 12/12 PASS | `test_workflow_dynamic_generic_schema_key_suffix_activity_argument_native.sh` PASS |

Both hosts preserve the generic-schema key-suffix projection at the Activity
argument boundary and reach the same succeeded terminal state. B74 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed dynamic generic schema index-suffix Activity batch B75

B75 covers a dynamic index projection with a static member suffix passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexSuffixActivityArgument.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-suffix-activity-argument` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_suffix_activity_argument_native.sh` PASS |

Both hosts preserve the generic-schema index-suffix projection at the Activity
argument boundary and reach the same succeeded terminal state. B75 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed dynamic generic schema index-suffix result sinks batch B76

B76 covers a dynamic index projection with a static member suffix across the
`output`, `publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexSuffixResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-suffix-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_suffix_result_sinks_native.sh` PASS |

Both hosts preserve the generic-schema index-suffix projection at all three
sink boundaries and reach the same succeeded terminal state. B76 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed dynamic generic schema index-key-suffix result sinks batch B77

B77 covers a dynamic index projection followed by a dynamic key and static
member suffix across the `output`, `publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaIndexKeySuffixResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-index-key-suffix-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_index_key_suffix_result_sinks_native.sh` PASS |

Both hosts preserve the index-key-suffix projection at all three sink
boundaries and reach the same succeeded terminal state. B77 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed dynamic generic schema key-suffix result sinks batch B78

B78 covers a dynamic key projection followed by a static member suffix across
the `output`, `publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicGenericSchemaKeySuffixResultSinks.vj` | `test-workflow-source-vm-dynamic-generic-schema-key-suffix-result-sinks` 12/12 PASS | `test_workflow_dynamic_generic_schema_key_suffix_result_sinks_native.sh` PASS |

Both hosts preserve the key-suffix projection at all three sink boundaries
and reach the same succeeded terminal state. B78 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed dynamic recursive generic schema result sinks batch B79

B79 covers a dynamic recursive generic schema result across the `output`,
`publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowDynamicRecursiveGenericSchemaResultSinks.vj` | `test-workflow-source-vm-dynamic-recursive-generic-schema-result-sinks` 12/12 PASS | `test_workflow_dynamic_recursive_generic_schema_result_sinks_native.sh` PASS |

Both hosts preserve the recursive generic schema result at all three sink
boundaries and reach the same succeeded terminal state. B79 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed recursive schema result sinks batch B80

B80 covers a recursive schema result across the `output`, `publish`, and
`artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowRecursiveSchemaResultSinks.vj` | `test-workflow-source-vm-recursive-schema-result-sinks` 12/12 PASS | `test_workflow_recursive_schema_result_sinks_native.sh` PASS |

Both hosts preserve the recursive schema result at all three sink boundaries
and reach the same succeeded terminal state. B80 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported generic schema dynamic Activity batch B81

B81 covers a dynamic projection from an imported generic schema passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericSchemaDynamicActivityArgument.vj` | `test-workflow-source-vm-imported-generic-schema-dynamic-activity-argument` 12/12 PASS | `test_workflow_imported_generic_schema_dynamic_activity_argument_native.sh` PASS |

Both hosts preserve the imported generic-schema projection at the Activity
argument boundary and reach the same succeeded terminal state. B81 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported generic aggregate Activity batch B82

B82 covers an aggregate value from an imported generic schema passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAggregateActivityArgument.vj` | `test-workflow-source-vm-imported-generic-aggregate-activity-argument` 12/12 PASS | `test_workflow_imported_generic_aggregate_activity_argument_native.sh` PASS |

Both hosts preserve the imported generic aggregate at the Activity argument
boundary and reach the same succeeded terminal state. B82 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed imported generic aggregate with-Activity batch B83

B83 covers an aggregate value from an imported generic schema passed through a
`with` Activity argument:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericAggregateWithActivityArgument.vj` | `test-workflow-source-vm-imported-generic-aggregate-with-activity-argument` 12/12 PASS | `test_workflow_imported_generic_aggregate_with_activity_argument_native.sh` PASS |

Both hosts preserve the imported generic aggregate through the `with` Activity
boundary and reach the same succeeded terminal state. B83 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed imported recursive nullable generic schema result sinks batch B84

B84 covers an imported recursive nullable generic schema result across the
`output`, `publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedRecursiveNullableGenericSchemaResultSinks.vj` | `test-workflow-source-vm-imported-recursive-nullable-generic-schema-result-sinks` 12/12 PASS | `test_workflow_imported_recursive_nullable_generic_schema_result_sinks_native.sh` PASS |

Both hosts preserve the imported recursive nullable generic result at all three
sink boundaries and reach the same succeeded terminal state. B84 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported recursive nullable generic Activity batch B85

B85 covers an imported recursive nullable generic projection passed to an
external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedRecursiveNullableGenericActivityArgument.vj` | `test-workflow-source-vm-imported-recursive-nullable-generic-activity-argument` 12/12 PASS | `test_workflow_imported_recursive_nullable_generic_activity_argument_native.sh` PASS |

Both hosts preserve the imported recursive nullable generic projection at the
Activity argument boundary and reach the same succeeded terminal state. B85
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed imported nullable reduce-result Activity batch B86

B86 covers an imported nullable reduce result passed into Activity arguments:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedNullableReduceResultActivityArguments.vj` | `test-workflow-source-vm-imported-nullable-reduce-result-activity-arguments` 12/12 PASS | `test_workflow_imported_nullable_reduce_result_activity_arguments_native.sh` PASS |

Both hosts preserve the imported nullable reduce result at the Activity
argument boundary and reach the same succeeded terminal state. B86 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported nullable reduce-result sinks batch B87

B87 covers an imported nullable reduce result across the `output`, `publish`,
and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedNullableReduceResultSinks.vj` | `test-workflow-source-vm-imported-nullable-reduce-result-sinks` 12/12 PASS | `test_workflow_imported_nullable_reduce_result_sinks_native.sh` PASS |

Both hosts preserve the imported nullable reduce result at all three sink
boundaries and reach the same succeeded terminal state. B87 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed imported nullable reduce-result artifact batch B88

B88 covers an imported nullable reduce result transported to the `artifact`
sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedNullableReduceResultArtifacts.vj` | `test-workflow-source-vm-imported-nullable-reduce-result-artifacts` 12/12 PASS | `test_workflow_imported_nullable_reduce_result_artifacts_native.sh` PASS |

Both hosts preserve the imported nullable reduce result at the artifact
boundary and reach the same succeeded terminal state. B88 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed imported reduce projection Activity batch B89

B89 covers an imported reduce-result projection passed into Activity
arguments:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedReduceResultProjectionActivityArguments.vj` | `test-workflow-source-vm-imported-reduce-projection-activity-arguments` 12/12 PASS | `test_workflow_imported_reduce_projection_activity_arguments_native.sh` PASS |

Both hosts preserve the imported reduce projection at the Activity argument
boundary and reach the same succeeded terminal state. B89 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed imported object-alias reduce projection batch B90

B90 covers an imported object-alias reduce-result projection passed into
Activity arguments:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedObjectAliasReduceResultProjectionActivityArguments.vj` | `test-workflow-source-vm-imported-object-alias-reduce-projection-activity-arguments` 12/12 PASS | `test_workflow_imported_object_alias_reduce_projection_activity_arguments_native.sh` PASS |

Both hosts preserve the imported object-alias reduce projection at the
Activity argument boundary and reach the same succeeded terminal state. B90
closes `1/1` selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Host-backed map aggregate imported nullable Activity batch B91

B91 covers a map aggregate result with an imported nullable value passed into
Activity arguments:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowMapAggregateResultImportedNullableActivityArguments.vj` | `test-workflow-source-vm-map-aggregate-result-imported-nullable-activity-arguments` 12/12 PASS | `test_workflow_map_aggregate_result_imported_nullable_activity_arguments_native.sh` PASS |

Both hosts preserve the imported nullable map aggregate at the Activity
argument boundary and reach the same succeeded terminal state. B91 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed nullable map aggregate Activity batch B92

B92 covers a nullable map aggregate result passed into Activity arguments,
including the native rejection gate for a non-nullable return mismatch:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowMapAggregateResultNullableActivityArguments.vj` | `test-workflow-source-vm-map-aggregate-result-nullable-activity-arguments` 12/12 PASS | `test_workflow_map_aggregate_result_nullable_activity_arguments_native.sh` positive and negative gates PASS |

Both hosts preserve the nullable map aggregate at the Activity argument
boundary and reject the incompatible non-nullable return path. B92 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed nullable reduce-result Activity batch B93

B93 covers a nullable reduce result passed into Activity arguments:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableReduceResultActivityArguments.vj` | `test-workflow-source-vm-nullable-reduce-result-activity-arguments` 12/12 PASS | `test_workflow_nullable_reduce_result_activity_arguments_native.sh` PASS |

Both hosts preserve the nullable reduce result at the Activity argument
boundary and reach the same succeeded terminal state. B93 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed nullable reduce-result sinks batch B94

B94 covers a nullable reduce result across the `output`, `publish`, and
`artifact` sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableReduceResultSinks.vj` | `test-workflow-source-vm-nullable-reduce-result-sinks` 12/12 PASS | `test_workflow_nullable_reduce_result_sinks_native.sh` PASS |

Both hosts preserve the nullable reduce result at all three sink boundaries
and reach the same succeeded terminal state. B94 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed nullable reduce-result artifact batch B95

B95 covers a nullable reduce result transported to the `artifact` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableReduceResultArtifacts.vj` | `test-workflow-source-vm-nullable-reduce-result-artifacts` 12/12 PASS | `test_workflow_nullable_reduce_result_artifacts_native.sh` PASS |

Both hosts preserve the nullable reduce result at the artifact boundary and
reach the same succeeded terminal state. B95 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed map result projection Activity batch B96

B96 covers a map aggregate result projection passed into Activity arguments:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowMapAggregateResultProjectionActivityArguments.vj` | `test-workflow-source-vm-map-projection-activity-arguments` 12/12 PASS | `test_workflow_map_result_projection_native.sh` with the Activity-arguments fixture override PASS |

Both hosts preserve the map result projection at the Activity argument
boundary and reach the same succeeded terminal state. B96 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed map with-Activity batch B97

B97 covers a map aggregate result transported through a `with` Activity
argument:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowMapAggregateResultWithActivityArguments.vj` | `test-workflow-source-vm-map-with-activity-arguments` 12/12 PASS | `test_workflow_map_result_projection_native.sh` with the with-Activity fixture override PASS |

Both hosts preserve the map result through the `with` Activity boundary and
reach the same succeeded terminal state. B97 closes `1/1` selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed reduce result projection Activity batch B98

B98 covers a reduce result projection passed into Activity arguments:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowReduceResultProjectionActivityArguments.vj` | `test-workflow-source-vm-reduce-projection-activity-arguments` 12/12 PASS | `test_workflow_reduce_projection_activity_arguments_native.sh` PASS |

Both hosts preserve the reduce result projection at the Activity argument
boundary and reach the same succeeded terminal state. B98 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed map compensation batch B99

B99 covers map-item compensation and its terminal compensation behavior:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowMapCompensation.vj` | `test-workflow-source-vm-map-compensation` 12/12 PASS | `test_workflow_map_compensation_native.sh` PASS |

Both hosts preserve the map compensation behavior and reach the same terminal
state. B99 closes `1/1` selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Host-backed map compensation snapshot batch B100

B100 covers the map-item compensation snapshot behavior:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowMapCompensation.vj` | `test-workflow-source-vm-map-compensation-snapshot` 12/12 PASS | `test_workflow_map_compensation_snapshot_native.sh` PASS |

Both hosts preserve the compensation snapshot and reach the same terminal
state. B100 closes `1/1` selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Host-backed imported nullable generic input member data sinks batch B101

B101 covers an imported nullable generic input member transported to the
workflow data sinks:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedNullableGenericInputMemberDataSinkBinding.vj` | `test-workflow-source-vm-imported-nullable-generic-input-member-data-sink` 12/12 PASS | `test_workflow_imported_nullable_generic_input_member_data_sink_native.sh` PASS |

Both hosts preserve the imported nullable input-member value at the data-sink
boundaries and reach the same succeeded terminal state. B101 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed imported generic input index-suffix Activity batch B102

B102 covers an imported generic input index projection with a static member
suffix passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputIndexSuffixActivityArgument.vj` | `test-workflow-source-vm-imported-generic-input-index-suffix-activity-argument` 12/12 PASS | `test_workflow_imported_generic_input_index_suffix_activity_native.sh` PASS |

Both hosts preserve the imported input index-suffix projection at the Activity
argument boundary and reach the same succeeded terminal state. B102 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported generic input index aggregate batch B103

B103 covers an imported generic input index projection through aggregate data
flow:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputIndexAggregateDataFlow.vj` | `test-workflow-source-vm-imported-generic-input-index-aggregate-data-flow` 12/12 PASS | `test_workflow_imported_generic_input_index_aggregate_data_flow_native.sh` PASS |

Both hosts preserve the imported input index aggregate through the data-flow
boundary and reach the same succeeded terminal state. B103 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed imported generic input key aggregate batch B104

B104 covers an imported generic input key projection through aggregate data
flow:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputKeyAggregateDataFlow.vj` | `test-workflow-source-vm-imported-generic-input-key-aggregate-data-flow` 12/12 PASS | `test_workflow_imported_generic_input_key_aggregate_data_flow_native.sh` PASS |

Both hosts preserve the imported input key aggregate through the data-flow
boundary and reach the same succeeded terminal state. B104 closes `1/1`
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed imported generic input key-suffix data flow batch B105

B105 covers an imported generic input key projection with a static member
suffix through data flow:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedGenericInputKeySuffixDataFlow.vj` | `test-workflow-source-vm-imported-generic-input-key-suffix-data-flow` 12/12 PASS | `test_workflow_imported_generic_input_key_suffix_data_flow_native.sh` PASS |

Both hosts preserve the imported input key-suffix projection through the
data-flow boundary and reach the same succeeded terminal state. B105 closes
`1/1` selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Environment recovery

The macOS arm64 native build initially failed because the target-matched
libsodium archive was absent from `.zig-cache`. The scoped recovery command
was:

```text
bash scripts/build/release/build_vendor_archives.sh macos-aarch64
```

The vendor archives were rebuilt successfully. No full workflow corpus was
run as part of this batch. After the runtime fix, a normal `zig build` was
also required to refresh the target-matched native archive before the native
host gate was rerun.

## Host-backed choose mutable object-member batch B106

B106 covers mutation of an object member selected by a `choose` branch:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowChooseMutableObjectMember.vj` | `test-workflow-source-vm-choose-mutable-object-member` 12/12 PASS | `test_workflow_choose_mutable_object_member_native.sh` PASS |

Both hosts preserve the selected mutable object-member update and reach the
same succeeded terminal state. B106 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed shallow object destructuring batch B107

B107 covers the canonical shallow object-pattern binding in the sequential
workflow entry scope:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowShallowObjectDestructuring.vj` | `test-workflow-source-vm-shallow-object-destructuring` 12/12 PASS | `test_workflow_shallow_object_destructuring_native.sh` PASS |

The VM owner had a stale negative assertion for array destructuring even
though shallow array/tuple destructuring is an accepted language contract.
The assertion was removed; no compiler compatibility path was added. Both
hosts now preserve the object-pattern bindings and reach the same succeeded
terminal state. B107 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed shallow array/tuple destructuring batch B108

B108 covers identifier-only shallow array and tuple pattern bindings in the
sequential workflow entry scope:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowShallowArrayDestructuring.vj` | `test-workflow-source-vm-shallow-array-destructuring` 12/12 PASS | `test_workflow_shallow_array_destructuring_native.sh` PASS |

Both hosts preserve the static array/tuple element projections and reach the
same succeeded terminal state. B108 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed nested array destructuring batch B109

B109 covers the bounded one-level nested array pattern with identifier leaves:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNestedArrayDestructuring.vj` | `test-workflow-source-vm-nested-array-destructuring` 12/12 PASS | `test_workflow_nested_array_destructuring_native.sh` PASS |

Both hosts preserve the nested static element projections and reach the same
succeeded terminal state. B109 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed nested struct destructuring batch B110

B110 covers the bounded one-level nested struct pattern with identifier leaves:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNestedStructDestructuring.vj` | `test-workflow-source-vm-nested-struct-destructuring` 12/12 PASS | `test_workflow_nested_struct_destructuring_native.sh` PASS |

Both hosts preserve the nested struct member projections and reach the same
succeeded terminal state. B110 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed array rest destructuring batch B111

B111 covers the accepted array rest-only pattern in the sequential workflow
entry scope:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowArrayRestDestructuring.vj` | `test-workflow-source-vm-array-rest-destructuring` 12/12 PASS | `test_workflow_array_rest_destructuring_native.sh` PASS |

Both hosts preserve the complete array rest value and reach the same
succeeded terminal state. B111 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed array prefix-plus-rest destructuring batch B112

B112 covers the accepted identifier-only fixed prefix followed by an array
rest binding:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowArrayPrefixRestDestructuring.vj` | `test-workflow-source-vm-array-prefix-rest-destructuring` 12/12 PASS | `test_workflow_array_prefix_rest_destructuring_native.sh` PASS |

Both hosts preserve the fixed prefix and sliced rest value and reach the same
succeeded terminal state. B112 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed nested applied-schema result member batch B113

B113 covers a nested member projection from an applied schema result:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNestedAppliedSchemaResultMember.vj` | `test-workflow-source-vm-nested-applied-schema-result-member` 12/12 PASS | `test_workflow_nested_applied_schema_result_member_native.sh` PASS |

Both hosts preserve the applied-schema nested member projection and reach the
same succeeded terminal state. B113 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed schema result sink probe batch B114

B114 covers the schema-result sink probe owner across the generated native
host boundary:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowSchemaResultSinkProbe.vj` | `test-workflow-source-vm-schema-result-sink-probe` 12/12 PASS | `test_workflow_schema_result_sink_probe_native.sh` PASS |

Both hosts preserve the schema-result sink contract and reach the same
succeeded terminal state. B114 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed float subtraction output batch B115

B115 covers a floating-point subtraction expression reaching the workflow
`output` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowFloatSubtractionOutput.vj` | `test-workflow-source-vm-float-subtraction-output` 12/12 PASS | `test_workflow_float_subtraction_output_native.sh` PASS |

Both hosts preserve the floating-point subtraction result and reach the same
succeeded terminal state. B115 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed float multiplication output batch B116

B116 covers a floating-point multiplication expression reaching the workflow
`output` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowFloatMultiplicationOutput.vj` | `test-workflow-source-vm-float-multiplication-output` 12/12 PASS | `test_workflow_float_multiplication_output_native.sh` PASS |

Both hosts preserve the floating-point multiplication result and reach the
same succeeded terminal state. B116 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed float division output batch B117

B117 covers a floating-point division expression reaching the workflow
`output` sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowFloatDivisionOutput.vj` | `test-workflow-source-vm-float-division-output` 12/12 PASS | `test_workflow_float_division_output_native.sh` PASS |

Both hosts preserve the floating-point division result and reach the same
succeeded terminal state. B117 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed float modulo output batch B118

B118 covers a floating-point modulo expression reaching the workflow `output`
sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowFloatModuloOutput.vj` | `test-workflow-source-vm-float-modulo-output` 12/12 PASS | `test_workflow_float_modulo_output_native.sh` PASS |

Both hosts preserve the floating-point modulo result and reach the same
succeeded terminal state. B118 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed parallel compensation batch B119

B119 covers compensation execution across a parallel workflow scope:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowParallelCompensation.vj` | `test-workflow-source-vm-parallel-compensation` 12/12 PASS | `test_workflow_parallel_compensation_native.sh` PASS |

Both hosts preserve parallel compensation behavior and reach the same
succeeded terminal state. B119 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed nullable generic schema result batch B120

B120 covers a nullable generic schema result at the workflow host boundary:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableGenericSchemaResult.vj` | `test-workflow-source-vm-nullable-generic-schema-result` 12/12 PASS | `test_workflow_nullable_generic_schema_result_native.sh` PASS |

Both hosts preserve the nullable generic result contract and reach the same
succeeded terminal state. B120 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed integer static-literal Activity batch B121

B121 covers a static integer literal passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowIntegerStaticLiteralWithActivity.vj` | `test-workflow-source-vm-integer-static-literal-with-activity` 12/12 PASS | `test_workflow_integer_static_literal_with_activity_native.sh` PASS |

Both hosts preserve the static integer Activity argument and reach the same
succeeded terminal state. B121 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed integer helper Activity batch B122

B122 covers an integer helper expression passed to an external Activity:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowIntegerHelperWithActivity.vj` | `test-workflow-source-vm-integer-helper-with-activity` 12/12 PASS | `test_workflow_integer_helper_with_activity_native.sh` PASS |

Both hosts preserve the integer helper result at the Activity boundary and
reach the same succeeded terminal state. B122 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed integer returning-Activity `with` batch B123

B123 covers an integer result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowIntegerReturningActivityWith.vj` | `test-workflow-source-vm-integer-returning-activity-with` 12/12 PASS | `test_workflow_integer_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning Activity result through the `with` body and
reach the same succeeded terminal state. B123 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed float returning-Activity `with` batch B124

B124 covers a floating-point result returned from an Activity and consumed by
a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowFloatReturningActivityWith.vj` | `test-workflow-source-vm-float-returning-activity-with` 12/12 PASS | `test_workflow_float_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning floating-point Activity result through the
`with` body and reach the same succeeded terminal state. B124 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed boolean returning-Activity `with` batch B125

B125 covers a boolean result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowBooleanReturningActivityWith.vj` | `test-workflow-source-vm-boolean-returning-activity-with` 12/12 PASS | `test_workflow_boolean_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning boolean Activity result through the `with`
body and reach the same succeeded terminal state. B125 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed string returning-Activity `with` batch B126

B126 covers a string result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowStringReturningActivityWith.vj` | `test-workflow-source-vm-string-returning-activity-with` 12/12 PASS | `test_workflow_string_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning string Activity result through the `with`
body and reach the same succeeded terminal state. B126 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed null returning-Activity `with` batch B127

B127 covers a null result returned from an Activity and consumed by a workflow
`with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullReturningActivityWith.vj` | `test-workflow-source-vm-null-returning-activity-with` 12/12 PASS | `test_workflow_null_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning null Activity result through the `with`
body and reach the same succeeded terminal state. B127 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed nullable-scalar returning-Activity `with` batch B128

B128 covers a nullable scalar result returned from an Activity and consumed by
a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableScalarReturningActivityWith.vj` | `test-workflow-source-vm-nullable-scalar-returning-activity-with` 12/12 PASS | `test_workflow_nullable_scalar_returning_activity_with_native.sh` PASS |

Both hosts preserve the nullable scalar Activity result through the `with`
body and reach the same succeeded terminal state. B128 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed object returning-Activity `with` batch B129

B129 covers an object result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowObjectReturningActivityWith.vj` | `test-workflow-source-vm-object-returning-activity-with` 12/12 PASS | `test_workflow_object_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning object Activity result through the `with`
body and reach the same succeeded terminal state. B129 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed any returning-Activity `with` batch B130

B130 covers an `any` result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowAnyReturningActivityWith.vj` | `test-workflow-source-vm-any-returning-activity-with` 12/12 PASS | `test_workflow_any_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning `any` Activity result through the `with`
body and reach the same succeeded terminal state. B130 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed nullable-object returning-Activity `with` batch B131

B131 covers a nullable object result returned from an Activity and consumed by
a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableObjectReturningActivityWith.vj` | `test-workflow-source-vm-nullable-object-returning-activity-with` 12/12 PASS | `test_workflow_nullable_object_returning_activity_with_native.sh` PASS |

Both hosts preserve the nullable object Activity result through the `with`
body and reach the same succeeded terminal state. B131 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed any-array returning-Activity `with` batch B132

B132 covers an `any` array result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowAnyArrayReturningActivityWith.vj` | `test-workflow-source-vm-any-array-returning-activity-with` 12/12 PASS | `test_workflow_any_array_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning `any` array Activity result through the
`with` body and reach the same succeeded terminal state. B132 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed nullable-array returning-Activity `with` batch B133

B133 covers a nullable array result returned from an Activity and consumed by
a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNullableArrayReturningActivityWith.vj` | `test-workflow-source-vm-nullable-array-returning-activity-with` 12/12 PASS | `test_workflow_nullable_array_returning_activity_with_native.sh` PASS |

Both hosts preserve the nullable array Activity result through the `with`
body and reach the same succeeded terminal state. B133 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed int-array returning-Activity `with` batch B134

B134 covers an integer-array result returned from an Activity and consumed by
a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowIntArrayReturningActivityWith.vj` | `test-workflow-source-vm-int-array-returning-activity-with` 12/12 PASS | `test_workflow_int_array_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning integer-array Activity result through the
`with` body and reach the same succeeded terminal state. B134 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed float-array returning-Activity `with` batch B135

B135 covers a floating-point array result returned from an Activity and
consumed by a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowFloatArrayReturningActivityWith.vj` | `test-workflow-source-vm-float-array-returning-activity-with` 12/12 PASS | `test_workflow_float_array_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning floating-point array Activity result through
the `with` body and reach the same succeeded terminal state. B135 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed bool-array returning-Activity `with` batch B136

B136 covers a boolean array result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowBoolArrayReturningActivityWith.vj` | `test-workflow-source-vm-bool-array-returning-activity-with` 12/12 PASS | `test_workflow_bool_array_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning boolean array Activity result through the
`with` body and reach the same succeeded terminal state. B136 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed string-array returning-Activity `with` batch B137

B137 covers a string array result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowStringArrayReturningActivityWith.vj` | `test-workflow-source-vm-string-array-returning-activity-with` 12/12 PASS | `test_workflow_string_array_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning string array Activity result through the
`with` body and reach the same succeeded terminal state. B137 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed object-array returning-Activity `with` batch B138

B138 covers an object array result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowObjectArrayReturningActivityWith.vj` | `test-workflow-source-vm-object-array-returning-activity-with` 12/12 PASS | `test_workflow_object_array_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning object array Activity result through the
`with` body and reach the same succeeded terminal state. B138 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed nested-int-array returning-Activity `with` batch B139

B139 covers a nested integer-array result returned from an Activity and
consumed by a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNestedIntArrayReturningActivityWith.vj` | `test-workflow-source-vm-nested-int-array-returning-activity-with` 12/12 PASS | `test_workflow_nested_int_array_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning nested integer-array Activity result through
the `with` body and reach the same succeeded terminal state. B139 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed named-schema returning-Activity `with` batch B140

B140 covers a named-schema result returned from an Activity and consumed by a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNamedSchemaReturningActivityWith.vj` | `test-workflow-source-vm-named-schema-returning-activity-with` 12/12 PASS | `test_workflow_named_schema_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning named-schema Activity result through the
`with` body and reach the same succeeded terminal state. B140 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed imported-schema returning-Activity `with` batch B141

B141 covers a result from an imported schema Activity and consumes it in a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedSchemaReturningActivityWith.vj` | `test-workflow-source-vm-imported-schema-returning-activity-with` 12/12 PASS | `test_workflow_imported_schema_returning_activity_with_native.sh` PASS |

Both hosts preserve the imported-schema Activity result through the `with`
body and reach the same succeeded terminal state. B141 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Host-backed generic-schema returning-Activity `with` batch B142

B142 covers a generic-schema result returned from an Activity and consumed by
a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericSchemaReturningActivityWith.vj` | `test-workflow-source-vm-generic-schema-returning-activity-with` 12/12 PASS | `test_workflow_generic_schema_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning generic-schema Activity result through the
`with` body and reach the same succeeded terminal state. B142 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed generic-alias schema returning-Activity `with` batch B143

B143 covers a generic-alias schema result returned from an Activity and
consumed by a workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericAliasSchemaReturningActivityWith.vj` | `test-workflow-source-vm-generic-alias-schema-returning-activity-with` 12/12 PASS | `test_workflow_generic_alias_schema_returning_activity_with_native.sh` PASS |

Both hosts preserve the returning generic-alias schema Activity result through
the `with` body and reach the same succeeded terminal state. B143 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed named-schema helper `with` Activity batch B144

B144 covers a named-schema helper result consumed by an Activity inside a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowNamedSchemaHelperWithActivity.vj` | `test-workflow-source-vm-named-schema-helper-with-activity` 12/12 PASS | `test_workflow_named_schema_helper_with_activity_native.sh` PASS |

Both hosts preserve the named-schema helper result at the Activity boundary
and reach the same succeeded terminal state. B144 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported-schema helper `with` Activity batch B145

B145 covers an imported-schema helper result consumed by an Activity inside a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedSchemaHelperWithActivity.vj` | `test-workflow-source-vm-imported-schema-helper-with-activity` 12/12 PASS | `test_workflow_imported_schema_helper_with_activity_native.sh` PASS |

Both hosts preserve the imported-schema helper result at the Activity
boundary and reach the same succeeded terminal state. B145 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed generic-schema helper `with` Activity batch B146

B146 covers a generic-schema helper result consumed by an Activity inside a
workflow `with` body:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowGenericSchemaHelperWithActivity.vj` | `test-workflow-source-vm-generic-schema-helper-with-activity` 12/12 PASS | `test_workflow_generic_schema_helper_with_activity_native.sh` PASS |

Both hosts preserve the generic-schema helper result at the Activity boundary
and reach the same succeeded terminal state. B146 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported-schema helper output batch B147

B147 covers an imported-schema helper result reaching the workflow `output`
sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedSchemaHelperOutput.vj` | `test-workflow-source-vm-imported-schema-helper-output` 12/12 PASS | `test_workflow_imported_schema_helper_output_native.sh` PASS |

Both hosts preserve the imported-schema helper result at the `output` sink and
reach the same succeeded terminal state. B147 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported-schema helper publish batch B148

B148 covers an imported-schema helper result reaching the workflow `publish`
sink:

| Fixture/owner | VM source host | Generated native host |
| --- | --- | --- |
| `workflowImportedSchemaHelperPublish.vj` | `test-workflow-source-vm-imported-schema-helper-publish` 12/12 PASS | `test_workflow_imported_schema_helper_publish_native.sh` PASS |

Both hosts preserve the imported-schema helper result at the `publish` sink
and reach the same succeeded terminal state. B148 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed imported-schema helper artifact batch B149

B149 covers an imported-schema helper result reaching the workflow `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowImportedSchemaHelperArtifact.vj` | `test-workflow-source-vm-imported-schema-helper-artifact` 12/12 PASS | `test_workflow_imported_schema_helper_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the imported-schema helper result at the artifact boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check; the native `vjls` session reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B149 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed generic-schema helper output batch B150

B150 covers a generic-schema helper result reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowGenericSchemaHelperOutput.vj` | `test-workflow-source-vm-generic-schema-helper-output` 12/12 PASS | `test_workflow_generic_schema_helper_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `Envelope<Order>` helper result at the output boundary
and reach the same succeeded terminal state, including the nested value and
history payload. The positive source passes the formatter check; native
`vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B150 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Host-backed generic-schema helper publish batch B151

B151 covers a generic-schema helper result reaching the workflow `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowGenericSchemaHelperPublish.vj` | `test-workflow-source-vm-generic-schema-helper-publish` 12/12 PASS | `test_workflow_generic_schema_helper_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `Envelope<Order>` helper result at the publish
boundary and reach the same succeeded terminal state. The positive source
passes the formatter check; native `vjls` reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B151 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed generic-schema helper artifact batch B152

B152 covers a generic-schema helper result reaching the workflow `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowGenericSchemaHelperArtifact.vj` | `test-workflow-source-vm-generic-schema-helper-artifact` 12/12 PASS | `test_workflow_generic_schema_helper_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `Envelope<Order>` helper result at the artifact
boundary and reach the same succeeded terminal state. The positive source
passes the formatter check; native `vjls` reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B152 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed float helper Activity batch B153

B153 covers a float-returning helper expression supplied to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatHelperWithActivity.vj` | `test-workflow-source-vm-float-helper-with-activity` 12/12 PASS | `test_workflow_float_helper_with_activity_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the float helper result at the Activity boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B153 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed string helper Activity batch B154

B154 covers a string-returning helper expression supplied to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowStringHelperWithActivity.vj` | `test-workflow-source-vm-string-helper-with-activity` 12/12 PASS | `test_workflow_string_helper_with_activity_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the string helper result at the Activity boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B154 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed null helper Activity batch B155

B155 covers a null-returning helper expression supplied to a nullable external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullHelperWithActivity.vj` | `test-workflow-source-vm-null-helper-with-activity` 12/12 PASS | `test_workflow_null_helper_with_activity_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the null helper result at the nullable Activity boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B155 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed boolean helper Activity batch B156

B156 covers a boolean-returning helper expression supplied to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowBooleanHelperWithActivity.vj` | `test-workflow-source-vm-boolean-helper-with-activity` 12/12 PASS | `test_workflow_boolean_helper_with_activity_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the boolean helper result at the Activity boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B156 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed nullable scalar helper Activity batch B157

B157 covers a nullable-scalar helper expression supplied to a nullable
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableScalarHelperWithActivity.vj` | `test-workflow-source-vm-nullable-scalar-helper-with-activity` 12/12 PASS | `test_workflow_nullable_scalar_helper_with_activity_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable scalar helper result at the Activity
boundary and reach the same succeeded terminal state. The positive source
passes the formatter check; native `vjls` reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B157 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed nullable scalar output helper batch B158

B158 covers a nullable-scalar helper result reaching the workflow `output`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableScalarOutputHelper.vj` | `test-workflow-source-vm-nullable-scalar-output-helper` 12/12 PASS | `test_workflow_nullable_scalar_output_helper_native.sh` PASS | `vjfmt --check` PASS | positive fixture 0 diagnostics |

Both hosts preserve the nullable scalar helper result at the output boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check and the native `vjls` positive fixture reports no diagnostic.
No dedicated invalid LSP fixture exists for this owner, so no negative
diagnostic claim is made. B158 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed nullable scalar publish helper batch B159

B159 covers a nullable-scalar helper result reaching the workflow `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableScalarPublishHelper.vj` | `test-workflow-source-vm-nullable-scalar-publish-helper` 12/12 PASS | `test_workflow_nullable_scalar_publish_helper_native.sh` PASS | `vjfmt --check` PASS | positive fixture 0 diagnostics |

Both hosts preserve the nullable scalar helper result at the publish boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check and the native `vjls` positive fixture reports no diagnostic.
No dedicated invalid LSP fixture exists for this owner, so no negative
diagnostic claim is made. B159 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed nullable scalar artifact binding batch B160

B160 covers a nullable scalar supplied by a workflow host and reaching the
`artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableScalarArtifactBinding.vj` | `test-workflow-source-vm-nullable-scalar-artifact-binding` 12/12 PASS | `test_workflow_nullable_scalar_artifact_binding_native.sh` PASS | `vjfmt --check` PASS | positive fixture 0 diagnostics |

Both hosts preserve the host-provided nullable scalar at the artifact
boundary and reach the same succeeded terminal state. The positive source
passes the formatter check and the native `vjls` positive fixture reports no
diagnostic. No dedicated invalid LSP fixture exists for this owner, so no
negative diagnostic claim is made. B160 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed nullable scalar artifact helper batch B161

B161 covers a nullable-scalar helper result reaching the workflow `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableScalarArtifactHelper.vj` | `test-workflow-source-vm-nullable-scalar-artifact-helper` 12/12 PASS | `test_workflow_nullable_scalar_artifact_helper_native.sh` PASS | `vjfmt --check` PASS | positive fixture 0 diagnostics |

Both hosts preserve the nullable scalar helper result at the artifact
boundary and reach the same succeeded terminal state. The positive source
passes the formatter check and the native `vjls` positive fixture reports no
diagnostic. No dedicated invalid LSP fixture exists for this owner, so no
negative diagnostic claim is made. B161 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed nullable scalar returning Activity artifact batch B162

B162 covers a nullable-scalar result returned by an external Activity and
reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableScalarReturningActivityArtifact.vj` | `test-workflow-source-vm-nullable-scalar-returning-activity-artifact` 12/12 PASS | `test_workflow_nullable_scalar_returning_activity_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable Activity result at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B162 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed nullable scalar returning Activity output batch B163

B163 covers a nullable-scalar result returned by an external Activity and
reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableScalarReturningActivityOutput.vj` | `test-workflow-source-vm-nullable-scalar-returning-activity-output` 12/12 PASS | `test_workflow_nullable_scalar_returning_activity_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable Activity result at the output boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B163 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed nullable scalar returning Activity publish batch B164

B164 covers a nullable-scalar result returned by an external Activity and
reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableScalarReturningActivityPublish.vj` | `test-workflow-source-vm-nullable-scalar-returning-activity-publish` 12/12 PASS | `test_workflow_nullable_scalar_returning_activity_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable Activity result at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B164 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed object helper output batch B165

B165 covers an object-returning helper result reaching the workflow `output`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectHelperOutput.vj` | `test-workflow-source-vm-object-helper-output` 12/12 PASS | `test_workflow_object_helper_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object helper payload at the output boundary and
reach the same succeeded terminal state, including the boolean and nullable
array members. The positive source passes the formatter check; native `vjls`
reports no diagnostic for the positive fixture and one `vjls/semantic` or
`vjls/llstar` diagnostic for the paired invalid fixture. B165 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed object helper publish batch B166

B166 covers an object-returning helper result reaching the workflow `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectHelperPublish.vj` | `test-workflow-source-vm-object-helper-publish` 12/12 PASS | `test_workflow_object_helper_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object helper payload at the publish boundary and
reach the same succeeded terminal state, including the boolean and nullable
array members. The positive source passes the formatter check; native `vjls`
reports no diagnostic for the positive fixture and one `vjls/semantic` or
`vjls/llstar` diagnostic for the paired invalid fixture. B166 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed object helper artifact batch B167

B167 covers an object-returning helper result reaching the workflow `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectHelperArtifact.vj` | `test-workflow-source-vm-object-helper-artifact` 12/12 PASS | `test_workflow_object_helper_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object helper payload at the artifact boundary and
reach the same succeeded terminal state, including the boolean and nullable
array members. The positive source passes the formatter check; native `vjls`
reports no diagnostic for the positive fixture and one `vjls/semantic` or
`vjls/llstar` diagnostic for the paired invalid fixture. B167 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Host-backed object returning Activity output batch B168

B168 covers an object result returned by an external Activity and reaching the
workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectReturningActivityOutput.vj` | `test-workflow-source-vm-object-returning-activity-output` 12/12 PASS | `test_workflow_object_returning_activity_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object Activity result at the output boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B168 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed object returning Activity publish batch B169

B169 covers an object result returned by an external Activity and reaching the
workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectReturningActivityPublish.vj` | `test-workflow-source-vm-object-returning-activity-publish` 12/12 PASS | `test_workflow_object_returning_activity_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object Activity result at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B169 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed object returning Activity artifact batch B170

B170 covers an object result returned by an external Activity and reaching the
workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectReturningActivityArtifact.vj` | `test-workflow-source-vm-object-returning-activity-artifact` 12/12 PASS | `test_workflow_object_returning_activity_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object Activity result at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B170 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed any output literal batch B171

B171 covers an `any` object literal reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyOutputLiteral.vj` | `test-workflow-source-vm-any-output-literal` 12/12 PASS | `test_workflow_any_output_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` literal payload at the output boundary and
reach the same succeeded terminal state, including its nested array values.
The positive source passes the formatter check; native `vjls` reports no
diagnostic for the positive fixture and one `vjls/semantic` or `vjls/llstar`
diagnostic for the paired invalid fixture. B171 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed any input/output batch B172

B172 covers a host-provided `any` value reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyInputOutput.vj` | `test-workflow-source-vm-any-input-output` 12/12 PASS | `test_workflow_any_input_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the host-provided `any` payload at the output boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B172 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed any helper output batch B173

B173 covers an `any`-returning helper result reaching the workflow `output`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyHelperOutput.vj` | `test-workflow-source-vm-any-helper-output` 12/12 PASS | `test_workflow_any_helper_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` helper payload at the output boundary and reach
the same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B173 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Host-backed any returning Activity output batch B174

B174 covers an `any` result returned by an external Activity and reaching the
workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyReturningActivityOutput.vj` | `test-workflow-source-vm-any-returning-activity-output` 12/12 PASS | `test_workflow_any_returning_activity_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` Activity result at the output boundary and reach
the same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B174 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Host-backed any publish literal batch B175

B175 covers an `any` object literal reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyPublishLiteral.vj` | `test-workflow-source-vm-any-publish-literal` 12/12 PASS | `test_workflow_any_publish_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` literal payload at the publish boundary and
reach the same succeeded terminal state, including its nested array values.
The positive source passes the formatter check; native `vjls` reports no
diagnostic for the positive fixture and one `vjls/semantic` or `vjls/llstar`
diagnostic for the paired invalid fixture. B175 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed any input/publish batch B176

B176 covers a host-provided `any` value reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyInputPublish.vj` | `test-workflow-source-vm-any-input-publish` 12/12 PASS | `test_workflow_any_input_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the host-provided `any` payload at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B176 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed any helper/publish batch B177

B177 covers an `any`-returning helper result reaching the workflow `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyHelperPublish.vj` | `test-workflow-source-vm-any-helper-publish` 12/12 PASS | `test_workflow_any_helper_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` helper payload at the publish boundary and reach
the same succeeded terminal state, including its nested array values. The
positive source passes the formatter check; native `vjls` reports no diagnostic
for the positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for
the paired invalid fixture. B177 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed any returning-Activity/publish batch B178

B178 covers an `any` result returned by an external Activity and reaching the
workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyReturningActivityPublish.vj` | `test-workflow-source-vm-any-returning-activity-publish` 12/12 PASS | `test_workflow_any_returning_activity_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` Activity result at the publish boundary and reach
the same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B178 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Host-backed any artifact literal batch B179

B179 covers an `any` object literal reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyArtifactLiteral.vj` | `test-workflow-source-vm-any-artifact-literal` 12/12 PASS | `test_workflow_any_artifact_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` literal payload at the artifact boundary and
reach the same succeeded terminal state, including its nested array values.
The positive source passes the formatter check; native `vjls` reports no
diagnostic for the positive fixture and one `vjls/semantic` or `vjls/llstar`
diagnostic for the paired invalid fixture. B179 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Host-backed any input/artifact batch B180

B180 covers a host-provided `any` value reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyInputArtifact.vj` | `test-workflow-source-vm-any-input-artifact` 12/12 PASS | `test_workflow_any_input_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the host-provided `any` payload at the artifact boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B180 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Host-backed any helper/artifact batch B181

B181 covers an `any`-returning helper result reaching the workflow `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyHelperArtifact.vj` | `test-workflow-source-vm-any-helper-artifact` 12/12 PASS | `test_workflow_any_helper_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` helper payload at the artifact boundary and reach
the same succeeded terminal state, including its nested array values. The
positive source passes the formatter check; native `vjls` reports no diagnostic
for the positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for
the paired invalid fixture. B181 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Host-backed any returning-Activity/artifact batch B182

B182 covers an `any` result returned by an external Activity and reaching the
workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowAnyReturningActivityArtifact.vj` | `test-workflow-source-vm-any-returning-activity-artifact` 12/12 PASS | `test_workflow_any_returning_activity_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the `any` Activity result at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B182 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Nullable-object output literal batch B183

B183 covers a nullable-object literal reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectOutputLiteral.vj` | `test-workflow-source-vm-nullable-object-output-literal` 12/12 PASS | `test_workflow_nullable_object_output_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object literal at the output boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B183 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Object output literal batch B184

B184 covers an object literal reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectOutputLiteral.vj` | `test-workflow-source-vm-object-output-literal` 12/12 PASS | `test_workflow_object_output_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object literal at the output boundary and reach the
same succeeded terminal state, including its nested array values. The positive
source passes the formatter check; native `vjls` reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B184 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Nullable-object input/output batch B185

B185 covers a nullable-object host input reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectInputOutput.vj` | `test-workflow-source-vm-nullable-object-input-output` 12/12 PASS | `test_workflow_nullable_object_input_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object host input at the output boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B185 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Object input/output batch B186

B186 covers an object host input reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectInputOutput.vj` | `test-workflow-source-vm-object-input-output` 12/12 PASS | `test_workflow_object_input_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object host input at the output boundary and reach the
same succeeded terminal state. The positive source passes the formatter check;
native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B186 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Nullable-object helper/output batch B187

B187 covers a nullable-object helper result reaching the workflow `output`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectHelperOutput.vj` | `test-workflow-source-vm-nullable-object-helper-output` 12/12 PASS | `test_workflow_nullable_object_helper_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object helper result at the output boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B187 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Nullable-object returning-Activity/output batch B188

B188 covers a nullable-object result returned by an external Activity and
reaching the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectReturningActivityOutput.vj` | `test-workflow-source-vm-nullable-object-returning-activity-output` 12/12 PASS | `test_workflow_nullable_object_returning_activity_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object Activity result at the output boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B188 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Nullable-object publish literal batch B189

B189 covers a nullable-object literal reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectPublishLiteral.vj` | `test-workflow-source-vm-nullable-object-publish-literal` 12/12 PASS | `test_workflow_nullable_object_publish_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object literal at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B189 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Object publish literal batch B190

B190 covers an object literal reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectPublishLiteral.vj` | `test-workflow-source-vm-object-publish-literal` 12/12 PASS | `test_workflow_object_publish_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object literal at the publish boundary and reach the
same succeeded terminal state, including its nested array values. The positive
source passes the formatter check; native `vjls` reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B190 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Nullable-object input/publish batch B191

B191 covers a nullable-object host input reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectInputPublish.vj` | `test-workflow-source-vm-nullable-object-input-publish` 12/12 PASS | `test_workflow_nullable_object_input_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object host input at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B191 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Object input/publish batch B192

B192 covers an object host input reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectInputPublish.vj` | `test-workflow-source-vm-object-input-publish` 12/12 PASS | `test_workflow_object_input_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object host input at the publish boundary and reach the
same succeeded terminal state. The positive source passes the formatter check;
native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B192 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Nullable-object helper/publish batch B193

B193 covers a nullable-object helper result reaching the workflow `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectHelperPublish.vj` | `test-workflow-source-vm-nullable-object-helper-publish` 12/12 PASS | `test_workflow_nullable_object_helper_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object helper result at the publish boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B193 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Nullable-object returning-Activity/publish batch B194

B194 covers a nullable-object result returned by an external Activity and
reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectReturningActivityPublish.vj` | `test-workflow-source-vm-nullable-object-returning-activity-publish` 12/12 PASS | `test_workflow_nullable_object_returning_activity_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object Activity result at the publish
boundary and reach the same succeeded terminal state. The positive source
passes the formatter check; native `vjls` reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B194 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Nullable-object artifact literal batch B195

B195 covers a nullable-object literal reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectArtifactLiteral.vj` | `test-workflow-source-vm-nullable-object-artifact-literal` 12/12 PASS | `test_workflow_nullable_object_artifact_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object literal at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B195 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Object artifact literal batch B196

B196 covers an object literal reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectArtifactLiteral.vj` | `test-workflow-source-vm-object-artifact-literal` 12/12 PASS | `test_workflow_object_artifact_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object literal at the artifact boundary and reach the
same succeeded terminal state, including its nested array values. The positive
source passes the formatter check; native `vjls` reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B196 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Nullable-object input/artifact batch B197

B197 covers a nullable-object host input reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectInputArtifact.vj` | `test-workflow-source-vm-nullable-object-input-artifact` 12/12 PASS | `test_workflow_nullable_object_input_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object host input at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B197 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Object input/artifact batch B198

B198 covers an object host input reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowObjectInputArtifact.vj` | `test-workflow-source-vm-object-input-artifact` 12/12 PASS | `test_workflow_object_input_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the object host input at the artifact boundary and reach
the same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B198 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Nullable-object helper/artifact batch B199

B199 covers a nullable-object helper result reaching the workflow `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectHelperArtifact.vj` | `test-workflow-source-vm-nullable-object-helper-artifact` 12/12 PASS | `test_workflow_nullable_object_helper_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object helper result at the artifact boundary
and reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B199 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Nullable-object returning-Activity/artifact batch B200

B200 covers a nullable-object result returned by an external Activity and
reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowNullableObjectReturningActivityArtifact.vj` | `test-workflow-source-vm-nullable-object-returning-activity-artifact` 12/12 PASS | `test_workflow_nullable_object_returning_activity_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the nullable-object Activity result at the artifact
boundary and reach the same succeeded terminal state. The positive source
passes the formatter check; native `vjls` reports no diagnostic for the
positive fixture and one `vjls/semantic` or `vjls/llstar` diagnostic for the
paired invalid fixture. B200 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

## Integer publish literal batch B201

B201 covers an integer literal reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerPublishLiteral.vj` | `test-workflow-source-vm-integer-publish-literal` 12/12 PASS | `test_workflow_integer_publish_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the integer literal at the publish boundary and reach the
same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B201 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Integer publish binding batch B202

B202 covers an integer workflow input binding reaching the `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerPublishBinding.vj` | `test-workflow-source-vm-integer-publish-binding` 12/12 PASS | `test_workflow_integer_publish_binding_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the integer input binding at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B202 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float publish binding batch B203

B203 covers a float workflow input binding reaching the `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatPublishBinding.vj` | `test-workflow-source-vm-float-publish-binding` 12/12 PASS | `test_workflow_float_publish_binding_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the float input binding at the publish boundary and reach
the same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B203 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Integer helper/publish batch B204

B204 covers an integer helper result reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerHelperPublish.vj` | `test-workflow-source-vm-integer-helper-publish` 12/12 PASS | `test_workflow_integer_helper_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the integer helper result at the publish boundary and reach
the same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B204 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Integer returning-Activity/publish batch B205

B205 covers an integer result returned by an external Activity and reaching
the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerReturningActivityPublish.vj` | `test-workflow-source-vm-integer-returning-activity-publish` 12/12 PASS | `test_workflow_integer_returning_activity_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the integer Activity result at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B205 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Integer returning-Activity/output batch B206

B206 covers an integer result returned by an external Activity and reaching
the workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerReturningActivityOutput.vj` | `test-workflow-source-vm-integer-returning-activity-output` 12/12 PASS | `test_workflow_integer_returning_activity_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the integer Activity result at the output boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B206 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Integer artifact literal batch B207

B207 covers an integer literal reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerArtifactLiteral.vj` | `test-workflow-source-vm-integer-artifact-literal` 12/12 PASS | `test_workflow_integer_artifact_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the integer literal at the artifact boundary and reach the
same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B207 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Integer artifact binding batch B208

B208 covers an integer workflow input binding reaching the `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerArtifactBinding.vj` | `test-workflow-source-vm-integer-artifact-binding` 12/12 PASS | `test_workflow_integer_artifact_binding_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the integer input binding at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B208 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Integer helper-artifact batch B209

B209 covers an integer value returned by a helper function and reaching the
workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerHelperArtifact.vj` | `test-workflow-source-vm-integer-helper-artifact` 12/12 PASS | `test_workflow_integer_helper_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the helper-produced integer at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B209 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Integer helper-output batch B210

B210 covers an integer value returned by a helper function and reaching the
workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerHelperOutput.vj` | `test-workflow-source-vm-integer-helper-output` 12/12 PASS | `test_workflow_integer_helper_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the helper-produced integer at the output boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B210 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Integer returning-Activity artifact batch B211

B211 covers an integer result returned by an external Activity and reaching
the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowIntegerReturningActivityArtifact.vj` | `test-workflow-source-vm-integer-returning-activity-artifact` 12/12 PASS | `test_workflow_integer_returning_activity_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the integer Activity result at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B211 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float artifact literal batch B212

B212 covers a float literal reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatArtifactLiteral.vj` | `test-workflow-source-vm-float-artifact-literal` 12/12 PASS | `test_workflow_float_artifact_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the float literal at the artifact boundary and reach the
same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B212 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Float publish literal batch B213

B213 covers a float literal reaching the workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatPublishLiteral.vj` | `test-workflow-source-vm-float-publish-literal` 12/12 PASS | `test_workflow_float_publish_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the float literal at the publish boundary and reach the
same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
`vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid fixture.
B213 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Float artifact binding batch B214

B214 covers a float workflow input binding reaching the `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatArtifactBinding.vj` | `test-workflow-source-vm-float-artifact-binding` 12/12 PASS | `test_workflow_float_artifact_binding_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the float input binding at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B214 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float helper-artifact batch B215

B215 covers a float value returned by a helper function and reaching the
workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatHelperArtifact.vj` | `test-workflow-source-vm-float-helper-artifact` 12/12 PASS | `test_workflow_float_helper_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the helper-produced float at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B215 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float helper-output batch B216

B216 covers a float value returned by a helper function and reaching the
workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatHelperOutput.vj` | `test-workflow-source-vm-float-helper-output` 12/12 PASS | `test_workflow_float_helper_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the helper-produced float at the output boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B216 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float helper-publish batch B217

B217 covers a float value returned by a helper function and reaching the
workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatHelperPublish.vj` | `test-workflow-source-vm-float-helper-publish` 12/12 PASS | `test_workflow_float_helper_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the helper-produced float at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B217 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float returning-Activity artifact batch B218

B218 covers a float result returned by an external Activity and reaching the
workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatReturningActivityArtifact.vj` | `test-workflow-source-vm-float-returning-activity-artifact` 12/12 PASS | `test_workflow_float_returning_activity_artifact_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the float Activity result at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B218 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float returning-Activity output batch B219

B219 covers a float result returned by an external Activity and reaching the
workflow `output` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatReturningActivityOutput.vj` | `test-workflow-source-vm-float-returning-activity-output` 12/12 PASS | `test_workflow_float_returning_activity_output_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the float Activity result at the output boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B219 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float returning-Activity publish batch B220

B220 covers a float result returned by an external Activity and reaching the
workflow `publish` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatReturningActivityPublish.vj` | `test-workflow-source-vm-float-returning-activity-publish` 12/12 PASS | `test_workflow_float_returning_activity_publish_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; paired invalid fixture 1 owning diagnostic |

Both hosts preserve the float Activity result at the publish boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one `vjls/semantic` or `vjls/llstar` diagnostic for the paired invalid
fixture. B220 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Boolean artifact literal batch B221

B221 covers a boolean literal reaching the workflow `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowBooleanArtifactLiteral.vj` | `test-workflow-source-vm-boolean-artifact-literal` 12/12 PASS | `test_workflow_boolean_artifact_literal_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; shared `workflowPublishInvalid.vj` sink-scope owner 1 diagnostic |

Both hosts preserve the boolean literal at the artifact boundary and reach
the same succeeded terminal state. The positive source passes the formatter
check; native `vjls` reports no diagnostic for the positive fixture and one
owning diagnostic for the canonical shared sink-scope negative fixture.
B221 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Boolean artifact binding batch B222

B222 covers a boolean workflow input binding reaching the `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowBooleanArtifactBinding.vj` | `test-workflow-source-vm-boolean-artifact-binding` 12/12 PASS | `test_workflow_boolean_artifact_binding_native.sh` PASS | `vjfmt --check` PASS | positive 0 diagnostics; shared `workflowPublishInvalid.vj` sink-scope owner 1 diagnostic |

Both hosts preserve the boolean input binding at the artifact boundary and
reach the same succeeded terminal state. The positive source passes the
formatter check; native `vjls` reports no diagnostic for the positive fixture
and one owning diagnostic for the canonical shared sink-scope negative
fixture. B222 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Object helper-with-Activity batch B223

B223 covers a pure helper-produced object passed to an external Activity
through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectHelperWithActivity.vj` | `test-workflow-source-vm-object-helper-with-activity` 12/12 PASS | `test_workflow_object_helper_with_activity_native.sh` PASS | `test_workflow_object_helper_with_activity_negative.sh` PASS (`expected string, got int`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical object (`value`, `tags`) through
the helper `with` Activity boundary and reach the same succeeded terminal
state. The invalid helper argument is rejected during semantic analysis before
Workflow IR/native publication; both sources pass the formatter check and
native `vjls` preserves the positive/negative diagnostic boundary. B223
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable object helper-with-Activity batch B224

B224 covers a pure helper-produced non-null object passed through a nullable
`object?` Activity `with` boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableObjectHelperWithActivity.vj` | `test-workflow-source-vm-nullable-object-helper-with-activity` 12/12 PASS | `test_workflow_nullable_object_helper_with_activity_native.sh` PASS | `test_workflow_nullable_object_helper_with_activity_negative.sh` PASS (`expected string, got int`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical nullable-object value
(`{"value":42}`) through the helper `with` Activity boundary and reach the
same succeeded terminal state. The invalid helper argument is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B224 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Any-array helper-with-Activity batch B225

B225 covers a mixed `[any]` array returned by a pure helper and passed to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayHelperWithActivity.vj` | `test-workflow-source-vm-any-array-helper-with-activity` 12/12 PASS | `test_workflow_any_array_helper_with_activity_native.sh` PASS | `test_workflow_any_array_helper_with_activity_negative.sh` PASS (`expected string, got int`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical mixed array
(`[42,"ready",true,null]`) through the helper `with` Activity boundary and
reach the same succeeded terminal state. The invalid helper argument is
rejected during semantic analysis before Workflow IR/native publication; both
sources pass the formatter check and native `vjls` preserves the
positive/negative diagnostic boundary. B225 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable array helper-with-Activity batch B226

B226 covers a nullable-integer array returned by a pure helper and passed to
an external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayHelperWithActivity.vj` | `test-workflow-source-vm-nullable-array-helper-with-activity` 12/12 PASS | `test_workflow_nullable_array_helper_with_activity_native.sh` PASS | `test_workflow_nullable_array_helper_with_activity_negative.sh` PASS (`expected string, got int`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical nullable array
(`[41,null,42]`) through the helper `with` Activity boundary and reach the
same succeeded terminal state. The invalid helper argument is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B226 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Int-array helper-with-Activity batch B227

B227 covers an integer array returned by a pure helper and passed to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayHelperWithActivity.vj` | `test-workflow-source-vm-int-array-helper-with-activity` 12/12 PASS | `test_workflow_int_array_helper_with_activity_native.sh` PASS | `test_workflow_int_array_helper_with_activity_negative.sh` PASS (`expected string, got int`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical integer array (`[41,42]`) through
the helper `with` Activity boundary and reach the same succeeded terminal
state. The invalid helper argument is rejected during semantic analysis before
Workflow IR/native publication; both sources pass the formatter check and
native `vjls` preserves the positive/negative diagnostic boundary. B227
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Float-array helper-with-Activity batch B228

B228 covers a float array returned by a pure helper and passed to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayHelperWithActivity.vj` | `test-workflow-source-vm-float-array-helper-with-activity` 12/12 PASS | `test_workflow_float_array_helper_with_activity_native.sh` PASS | `test_workflow_float_array_helper_with_activity_negative.sh` PASS (`expected string, got float`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical float array (`[2.5,4]`) through
the helper `with` Activity boundary and reach the same succeeded terminal
state. The invalid helper argument is rejected during semantic analysis before
Workflow IR/native publication; both sources pass the formatter check and
native `vjls` preserves the positive/negative diagnostic boundary. B228
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Bool-array helper-with-Activity batch B229

B229 covers a boolean array returned by a pure helper and passed to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayHelperWithActivity.vj` | `test-workflow-source-vm-bool-array-helper-with-activity` 12/12 PASS | `test_workflow_bool_array_helper_with_activity_native.sh` PASS | `test_workflow_bool_array_helper_with_activity_negative.sh` PASS (`expected string, got bool`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical boolean array (`[true,false]`)
through the helper `with` Activity boundary and reach the same succeeded
terminal state. The invalid helper argument is rejected during semantic
analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B229 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## String-array helper-with-Activity batch B230

B230 covers a string array returned by a pure helper and passed to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayHelperWithActivity.vj` | `test-workflow-source-vm-string-array-helper-with-activity` 12/12 PASS | `test_workflow_string_array_helper_with_activity_native.sh` PASS | `test_workflow_string_array_helper_with_activity_negative.sh` PASS (`expected int, got string`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical string array
(`["ready","done"]`) through the helper `with` Activity boundary and reach
the same succeeded terminal state. The invalid helper argument is rejected
during semantic analysis before Workflow IR/native publication; both sources
pass the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B230 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Object-array helper-with-Activity batch B231

B231 covers an object array returned by a pure helper and passed to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayHelperWithActivity.vj` | `test-workflow-source-vm-object-array-helper-with-activity` 12/12 PASS | `test_workflow_object_array_helper_with_activity_native.sh` PASS | `test_workflow_object_array_helper_with_activity_negative.sh` PASS (`expected string, got int`, analysis rejection) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical object array
(`[{"value":41},{"value":42}]`) through the helper `with` Activity boundary
and reach the same succeeded terminal state. The invalid helper argument is
rejected during semantic analysis before Workflow IR/native publication; both
sources pass the formatter check and native `vjls` preserves the
positive/negative diagnostic boundary. B231 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Integer input-with-Activity batch B232

B232 covers a declared integer workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerInputWithActivity.vj` | `test-workflow-source-vm-integer-input-with-activity` 12/12 PASS | `test_workflow_integer_input_with_activity_native.sh` PASS | `test_workflow_integer_input_with_activity_negative.sh` PASS (string passed to integer Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `orderId` integer and deliver it
unchanged through the `with` Activity boundary, reaching the same succeeded
terminal state. The incompatible string expression is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B232 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Float input-with-Activity batch B233

B233 covers a declared float workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatInputWithActivity.vj` | `test-workflow-source-vm-float-input-with-activity` 12/12 PASS | `test_workflow_float_input_with_activity_native.sh` PASS | `test_workflow_float_input_with_activity_negative.sh` PASS (string passed to float Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `ratio` float and deliver it
unchanged through the `with` Activity boundary, reaching the same succeeded
terminal state. The incompatible string expression is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B233 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Boolean input-with-Activity batch B234

B234 covers a declared boolean workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanInputWithActivity.vj` | `test-workflow-source-vm-boolean-input-with-activity` 12/12 PASS | `test_workflow_boolean_input_with_activity_native.sh` PASS | `test_workflow_boolean_input_with_activity_negative.sh` PASS (string passed to bool Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `enabled` boolean and deliver it
unchanged through the `with` Activity boundary, reaching the same succeeded
terminal state. The incompatible string expression is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B234 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## String input-with-Activity batch B235

B235 covers a declared string workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringInputWithActivity.vj` | `test-workflow-source-vm-string-input-with-activity` 12/12 PASS | `test_workflow_string_input_with_activity_native.sh` PASS | `test_workflow_string_input_with_activity_negative.sh` PASS (integer passed to string Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `message` string and deliver it
unchanged through the `with` Activity boundary, reaching the same succeeded
terminal state. The incompatible integer expression is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B235 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Null input-with-Activity batch B236

B236 covers a declared nullable integer workflow input resolved as null and
passed to an external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullInputWithActivity.vj` | `test-workflow-source-vm-null-input-with-activity` 12/12 PASS | `test_workflow_null_input_with_activity_native.sh` PASS | `test_workflow_null_input_with_activity_negative.sh` PASS (string passed to `int?` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve `value: int?` to the canonical null and deliver it
unchanged through the `with` Activity boundary, reaching the same succeeded
terminal state. The incompatible string expression is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B236 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Object input-with-Activity batch B237

B237 covers a declared object workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectInputWithActivity.vj` | `test-workflow-source-vm-object-input-with-activity` 12/12 PASS | `test_workflow_object_input_with_activity_native.sh` PASS | `test_workflow_object_input_with_activity_negative.sh` PASS (integer passed to object Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `payload` object and deliver it
unchanged through the `with` Activity boundary, reaching the same succeeded
terminal state. The incompatible integer expression is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B237 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Any input-with-Activity batch B238

B238 covers a declared `any` workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyInputWithActivity.vj` | `test-workflow-source-vm-any-input-with-activity` 12/12 PASS | `test_workflow_any_input_with_activity_native.sh` PASS | `test_workflow_any_input_with_activity_negative.sh` PASS (undefined expression rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `payload` any-value input and
deliver it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The undefined expression is rejected during
semantic analysis before Workflow IR/native publication; both sources pass
the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B238 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Nullable object input-with-Activity batch B239

B239 covers a declared nullable object workflow input passed unchanged to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableObjectInputWithActivity.vj` | `test-workflow-source-vm-nullable-object-input-with-activity` 12/12 PASS | `test_workflow_nullable_object_input_with_activity_native.sh` PASS | `test_workflow_nullable_object_input_with_activity_negative.sh` PASS (array passed to `object?` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical nullable `payload` object input and
deliver it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible array expression is rejected
during semantic analysis before Workflow IR/native publication; both sources
pass the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B239 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Any-array input-with-Activity batch B240

B240 covers a declared `[any]` workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayInputWithActivity.vj` | `test-workflow-source-vm-any-array-input-with-activity` 12/12 PASS | `test_workflow_any_array_input_with_activity_native.sh` PASS | `test_workflow_any_array_input_with_activity_negative.sh` PASS (scalar passed to `[any]` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `items: [any]` host array and deliver
it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible scalar expression is rejected
during semantic analysis before Workflow IR/native publication; both sources
pass the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B240 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Nullable-array input-with-Activity batch B241

B241 covers a declared `[int?]` workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayInputWithActivity.vj` | `test-workflow-source-vm-nullable-array-input-with-activity` 12/12 PASS | `test_workflow_nullable_array_input_with_activity_native.sh` PASS | `test_workflow_nullable_array_input_with_activity_negative.sh` PASS (array containing a string passed to `[int?]` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `items: [int?]` host array and deliver
it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible array element is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B241 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Int-array input-with-Activity batch B242

B242 covers a declared `[int]` workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayInputWithActivity.vj` | `test-workflow-source-vm-int-array-input-with-activity` 12/12 PASS | `test_workflow_int_array_input_with_activity_native.sh` PASS | `test_workflow_int_array_input_with_activity_negative.sh` PASS (array containing a string passed to `[int]` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `items: [int]` host array and deliver
it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible array element is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B242 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Float-array input-with-Activity batch B243

B243 covers a declared `[float]` workflow input passed unchanged to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayInputWithActivity.vj` | `test-workflow-source-vm-float-array-input-with-activity` 12/12 PASS | `test_workflow_float_array_input_with_activity_native.sh` PASS | `test_workflow_float_array_input_with_activity_negative.sh` PASS (array containing a string passed to `[float]` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `items: [float]` host array and
deliver it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible array element is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B243 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Bool-array input-with-Activity batch B244

B244 covers a declared `[bool]` workflow input passed unchanged to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayInputWithActivity.vj` | `test-workflow-source-vm-bool-array-input-with-activity` 12/12 PASS | `test_workflow_bool_array_input_with_activity_native.sh` PASS | `test_workflow_bool_array_input_with_activity_negative.sh` PASS (array containing a string passed to `[bool]` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `items: [bool]` host array and
deliver it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible array element is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B244 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## String-array input-with-Activity batch B245

B245 covers a declared `[string]` workflow input passed unchanged to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayInputWithActivity.vj` | `test-workflow-source-vm-string-array-input-with-activity` 12/12 PASS | `test_workflow_string_array_input_with_activity_native.sh` PASS | `test_workflow_string_array_input_with_activity_negative.sh` PASS (array containing an integer passed to `[string]` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `items: [string]` host array and
deliver it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible array element is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B245 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Object-array input-with-Activity batch B246

B246 covers a declared `[object]` workflow input passed unchanged to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayInputWithActivity.vj` | `test-workflow-source-vm-object-array-input-with-activity` 12/12 PASS | `test_workflow_object_array_input_with_activity_native.sh` PASS | `test_workflow_object_array_input_with_activity_negative.sh` PASS (array containing an integer passed to `[object]` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `items: [object]` host array and
deliver it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible array element is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B246 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Nested-int-array input-with-Activity batch B247

B247 covers a declared `[[int]]` workflow input passed unchanged to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayInputWithActivity.vj` | `test-workflow-source-vm-nested-int-array-input-with-activity` 12/12 PASS | `test_workflow_nested_int_array_input_with_activity_native.sh` PASS | `test_workflow_nested_int_array_input_with_activity_negative.sh` PASS (nested array containing a string passed to `[[int]]` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `items: [[int]]` host array and
deliver it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible nested element is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B247 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Named-schema input-with-Activity batch B248

B248 covers a named `Customer` schema workflow input passed unchanged to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNamedSchemaInputWithActivity.vj` | `test-workflow-source-vm-named-schema-input-with-activity` 12/12 PASS | `test_workflow_named_schema_input_with_activity_native.sh` PASS | `test_workflow_named_schema_input_with_activity_negative.sh` PASS (anonymous object passed to named `Customer` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `customer: Customer` host input and
deliver it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The anonymous object expression is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B248 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Named-schema input-output batch B249

B249 covers a named `Customer` schema input forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNamedSchemaInputOutput.vj` | `test-workflow-source-vm-named-schema-input-output` 12/12 PASS | `test_workflow_named_schema_input_output_native.sh` PASS | `test_workflow_named_schema_input_output_negative.sh` PASS (missing `Customer` member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `customer: Customer` input and
forward it through the `output` boundary, reaching the same succeeded
terminal state. The missing schema member is rejected during semantic analysis
before Workflow IR/native publication; both sources pass the formatter check
and native `vjls` preserves the positive/negative diagnostic boundary. B249
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Named-schema input-publish batch B250

B250 covers a named `Customer` schema input forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNamedSchemaInputPublish.vj` | `test-workflow-source-vm-named-schema-input-publish` 12/12 PASS | `test_workflow_named_schema_input_publish_native.sh` PASS | `test_workflow_named_schema_input_publish_negative.sh` PASS (missing `Customer` member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `customer: Customer` input and
forward it through the `publish` boundary, reaching the same succeeded
terminal state. The missing schema member is rejected during semantic analysis
before Workflow IR/native publication; both sources pass the formatter check
and native `vjls` preserves the positive/negative diagnostic boundary. B250
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Named-schema input-artifact batch B251

B251 covers a named `Customer` schema input forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNamedSchemaInputArtifact.vj` | `test-workflow-source-vm-named-schema-input-artifact` 12/12 PASS | `test_workflow_named_schema_input_artifact_native.sh` PASS | `test_workflow_named_schema_input_artifact_negative.sh` PASS (missing `Customer` member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical `customer: Customer` input and
forward it through the `artifact` boundary, reaching the same succeeded
terminal state. The missing schema member is rejected during semantic analysis
before Workflow IR/native publication; both sources pass the formatter check
and native `vjls` preserves the positive/negative diagnostic boundary. B251
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported-schema input-with-Activity batch B252

B252 covers an imported `Customer` schema workflow input passed unchanged to an
external Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedSchemaInputWithActivity.vj` | `test-workflow-source-vm-imported-schema-input-with-activity` 12/12 PASS | `test_workflow_imported_schema_input_with_activity_native.sh` PASS | `test_workflow_imported_schema_input_with_activity_negative.sh` PASS (integer passed to imported `Customer` Activity rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical imported `Customer` input and deliver
it unchanged through the `with` Activity boundary, reaching the same
succeeded terminal state. The incompatible integer is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B252 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Imported-schema input-output batch B253

B253 covers an imported `Customer` schema input forwarded to an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedSchemaInputOutput.vj` | `test-workflow-source-vm-imported-schema-input-output` 12/12 PASS | `test_workflow_imported_schema_input_output_native.sh` PASS | `test_workflow_imported_schema_input_output_negative.sh` PASS (missing imported `Customer` member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical imported `Customer` input and forward
it through the `output` boundary, reaching the same succeeded terminal state.
The missing schema member is rejected during semantic analysis before Workflow
IR/native publication; both sources pass the formatter check and native `vjls`
preserves the positive/negative diagnostic boundary. B253 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Imported-schema input-publish batch B254

B254 covers an imported `Customer` schema input forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedSchemaInputPublish.vj` | `test-workflow-source-vm-imported-schema-input-publish` 12/12 PASS | `test_workflow_imported_schema_input_publish_native.sh` PASS | `test_workflow_imported_schema_input_publish_negative.sh` PASS (missing imported `Customer` member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical imported `Customer` input and forward
it through the `publish` boundary, reaching the same succeeded terminal state.
The missing schema member is rejected during semantic analysis before Workflow
IR/native publication; both sources pass the formatter check and native `vjls`
preserves the positive/negative diagnostic boundary. B254 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Imported-schema input-artifact batch B255

B255 covers an imported `Customer` schema input forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedSchemaInputArtifact.vj` | `test-workflow-source-vm-imported-schema-input-artifact` 12/12 PASS | `test_workflow_imported_schema_input_artifact_native.sh` PASS | `test_workflow_imported_schema_input_artifact_negative.sh` PASS (missing imported `Customer` member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical imported `Customer` input and forward
it through the `artifact` boundary, reaching the same succeeded terminal
state. The missing schema member is rejected during semantic analysis before
Workflow IR/native publication; both sources pass the formatter check and
native `vjls` preserves the positive/negative diagnostic boundary. B255 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported-generic input-output batch B256

B256 covers an imported generic `Envelope<Order>` input forwarded to an
`output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericInputOutput.vj` | `test-workflow-source-vm-imported-generic-input-output` 12/12 PASS | `test_workflow_imported_generic_input_output_native.sh` PASS | `test_workflow_imported_generic_input_output_negative.sh` PASS (missing imported generic member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical imported `Envelope<Order>` input and
forward it through the `output` boundary, reaching the same succeeded terminal
state. The missing generic-schema member is rejected during semantic analysis
before Workflow IR/native publication; both sources pass the formatter check
and native `vjls` preserves the positive/negative diagnostic boundary. B256
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported-generic input-publish batch B257

B257 covers an imported generic `Envelope<Order>` input forwarded to a
`publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericInputPublish.vj` | `test-workflow-source-vm-imported-generic-input-publish` 12/12 PASS | `test_workflow_imported_generic_input_publish_native.sh` PASS | `test_workflow_imported_generic_input_publish_negative.sh` PASS (missing imported generic member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical imported `Envelope<Order>` input and
forward it through the `publish` boundary, reaching the same succeeded
terminal state. The missing generic-schema member is rejected during semantic
analysis before Workflow IR/native publication; both sources pass the formatter
check and native `vjls` preserves the positive/negative diagnostic boundary.
B257 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Imported-generic input-artifact batch B258

B258 covers an imported generic `Envelope<Order>` input forwarded to an
`artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericInputArtifact.vj` | `test-workflow-source-vm-imported-generic-input-artifact` 12/12 PASS | `test_workflow_imported_generic_input_artifact_native.sh` PASS | `test_workflow_imported_generic_input_artifact_negative.sh` PASS (missing imported generic member rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical imported `Envelope<Order>` input and
forward it through the `artifact` boundary, reaching the same succeeded
terminal state. The missing generic-schema member is rejected during semantic
analysis before Workflow IR/native publication; both sources pass the formatter
check and native `vjls` preserves the positive/negative diagnostic boundary.
B258 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Static-struct Activity argument batch B259

B259 covers a statically constructed `Order` value passed to an external
Activity through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStaticStructWithActivityArgument.vj` | `test-workflow-source-vm-static-struct-with-activity-argument` 12/12 PASS | `test_workflow_static_struct_with_activity_argument_native.sh` PASS | `test_workflow_static_struct_with_activity_argument_negative.sh` PASS (invalid `Order.id` field type rejected during analysis with owning diagnostic) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts construct the canonical `Order` value and deliver it
through the `with` Activity boundary, reaching the same succeeded terminal
state. The invalid `id` field type is rejected during semantic analysis before
Workflow IR/native publication; both sources pass the formatter check and
native `vjls` preserves the positive/negative diagnostic boundary. B259 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Static-struct parallel Activity batch B260

B260 covers a statically constructed `Order` value passed to an external
Activity inside native `parallel`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStaticStructWithActivityParallel.vj` | `test-workflow-source-vm-static-struct-with-activity-parallel` 12/12 PASS | `test_workflow_static_struct_with_activity_parallel_native.sh` PASS | shared `workflowStaticStructResultSinksInvalid.vj` type-mismatch owner (no B260-specific negative fixture) | positive B260 + shared negative PASS | shared `workflowStaticStructResultSinks.vj` / `workflowStaticStructResultSinksInvalid.vj`: 2 cases passed |

The positive VM and native hosts construct the canonical `Order` value, pass it
to `consume` inside `parallel`, and reach the same succeeded terminal state.
The shared negative fixture rejects the invalid `Order.id` field before
Workflow IR/native publication; the B260 positive source and shared negative
source pass formatting, and native `vjls` preserves the corresponding
positive/negative diagnostic boundary. B260 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Recursive-nullable generic static-output batch B261

B261 covers a recursively nullable `Tree` value constructed for an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericStaticOutput.vj` | `test-workflow-source-vm-recursive-nullable-generic-static-output` 12/12 PASS | `test_workflow_recursive_nullable_generic_static_output_native.sh` PASS | `test_workflow_recursive_nullable_generic_static_output_negative.sh` PASS (invalid nullable `Tree.value` type rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts construct the canonical recursive nullable `Tree` value,
including its nullable child collection, and forward it through the `output`
boundary to the same succeeded terminal state. The invalid `value` field type
is rejected during semantic analysis before Workflow IR/native publication;
both sources pass the formatter check and native `vjls` preserves the
positive/negative diagnostic boundary. B261 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Recursive-nullable generic host-output batch B262

B262 covers a nullable recursive `Tree` host input forwarded to an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericHostOutput.vj` | `test-workflow-source-vm-recursive-nullable-generic-host-output` 12/12 PASS | `test_workflow_recursive_nullable_generic_host_output_native.sh` PASS | `test_workflow_recursive_nullable_generic_host_output_negative.sh` PASS (undefined output expression rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts resolve the canonical nullable recursive `payload: Tree?`
host input and forward it through the `output` boundary to the same succeeded
terminal state. The undefined expression is rejected during semantic analysis
before Workflow IR/native publication; both sources pass the formatter check
and native `vjls` preserves the positive/negative diagnostic boundary. B262
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable generic evaluator-output batch B263

B263 covers a helper-produced recursively nullable `Tree` value forwarded to an
`output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericEvaluatorOutput.vj` | `test-workflow-source-vm-recursive-nullable-generic-evaluator-output` 12/12 PASS | `test_workflow_recursive_nullable_generic_evaluator_output_native.sh` PASS | `test_workflow_recursive_nullable_generic_evaluator_output_negative.sh` PASS (invalid recursive `Tree.value` type rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts construct the canonical recursive nullable `Tree` through
`makeTree()` and forward its result through the `output` boundary to the same
succeeded terminal state. The invalid recursive field type is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B263 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Nullable-generic evaluator-sinks batch B264

B264 covers a nullable generic evaluator result reaching the `output`,
`publish`, and `artifact` sinks:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableGenericEvaluatorSinks.vj` | `test-workflow-source-vm-nullable-generic-evaluator-sinks` 12/12 PASS | `test_workflow_nullable_generic_evaluator_sinks_native.sh` PASS | direct invalid-source analysis PASS (no dedicated negative script; `Payload.value` string rejected as expected) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the canonical `identity<Payload?>` results across
the `output`, `publish`, and `artifact` boundaries and reach the same
succeeded terminal state. The invalid `Payload.value` type is rejected during
semantic analysis before Workflow IR/native publication; both sources pass the
formatter check and native `vjls` preserves the positive/negative diagnostic
boundary. B264 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Recursive-nullable returning-Activity output batch B265

B265 covers an external Activity returning a nullable recursive `Tree` value
that is forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableReturningActivityOutput.vj` | `test-workflow-source-vm-recursive-nullable-returning-activity-output` 12/12 PASS | `test_workflow_recursive_nullable_returning_activity_output_native.sh` PASS | `test_workflow_recursive_nullable_returning_activity_output_negative.sh` PASS (wrong Activity argument type rejected during analysis) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the nullable recursive `Tree?` result returned by
`produce(41)` and forward it through the `output` boundary to the same
succeeded terminal state. The incompatible Activity argument is rejected
during semantic analysis before Workflow IR/native publication; both sources
pass the formatter check and native `vjls` preserves the positive/negative
diagnostic boundary. B265 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Boolean returning-Activity output batch B266

B266 covers a boolean result returned by an external Activity and forwarded to
an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanReturningActivityOutput.vj` | `test-workflow-source-vm-boolean-returning-activity-output` 12/12 PASS | `test_workflow_boolean_returning_activity_output_native.sh` PASS | shared `workflowBooleanReturningActivityPublishInvalid.vj` parameter-mismatch owner (no B266-specific output negative fixture) | positive B266 + shared negative PASS | B266 positive + shared `workflowBooleanReturningActivityPublishInvalid.vj`: 2 cases passed |

The positive VM and native hosts preserve the boolean result from
`produceBool(2)` and forward it through the `output` boundary to the same
succeeded terminal state. The shared negative fixture rejects the wrong
Activity argument type before Workflow IR/native publication; the B266 source
and shared negative source pass formatting, and native `vjls` preserves the
corresponding positive/negative diagnostic boundary. B266 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Boolean returning-Activity publish batch B267

B267 covers a boolean result returned by an external Activity and forwarded to
a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanReturningActivityPublish.vj` | `test-workflow-source-vm-boolean-returning-activity-publish` 12/12 PASS | `test_workflow_boolean_returning_activity_publish_native.sh` PASS | direct invalid-source analysis PASS (no dedicated negative script; wrong `produceBool` argument rejected) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the boolean result from `produceBool(2)` and
forward it through the `publish` boundary to the same succeeded terminal
state. The incompatible Activity argument is rejected during semantic analysis
before Workflow IR/native publication; both sources pass the formatter check
and native `vjls` preserves the positive/negative diagnostic boundary. B267
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## String returning-Activity output batch B268

B268 covers a string result returned by an external Activity and forwarded to
an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringReturningActivityOutput.vj` | `test-workflow-source-vm-string-returning-activity-output` 12/12 PASS | `test_workflow_string_returning_activity_output_native.sh` PASS | direct invalid-source analysis PASS (no dedicated negative script; wrong Activity argument rejected) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the string result from `produceString(2)` and
forward it through the `output` boundary to the same succeeded terminal state.
The incompatible Activity argument is rejected during semantic analysis before
Workflow IR/native publication; both sources pass the formatter check and
native `vjls` preserves the positive/negative diagnostic boundary. B268 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## String returning-Activity publish batch B269

B269 covers a string result returned by an external Activity and forwarded to
a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringReturningActivityPublish.vj` | `test-workflow-source-vm-string-returning-activity-publish` 12/12 PASS | `test_workflow_string_returning_activity_publish_native.sh` PASS | direct invalid-source analysis PASS (no dedicated negative script; wrong Activity argument rejected) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the string result from `produceString(2)` and
forward it through the `publish` boundary to the same succeeded terminal state.
The incompatible Activity argument is rejected during semantic analysis before
Workflow IR/native publication; both sources pass the formatter check and
native `vjls` preserves the positive/negative diagnostic boundary. B269 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## String publish literal batch B270

B270 covers a string literal forwarded directly to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringPublishLiteral.vj` | `test-workflow-source-vm-string-publish-literal` 12/12 PASS | `test_workflow_string_publish_literal_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B270-specific negative fixture/script) | positive B270 PASS | B270 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the string literal at the `publish`
boundary and reach the same succeeded terminal state. The shared negative
fixture rejects an unsupported evaluator expression before Workflow IR/native
publication; the B270 source passes the formatter check and native `vjls`
preserves the corresponding positive/negative diagnostic boundary. B270
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## String publish binding batch B271

B271 covers a string workflow input binding forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringPublishBinding.vj` | `test-workflow-source-vm-string-publish-binding` 12/12 PASS | `test_workflow_string_publish_binding_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B271-specific negative fixture/script) | positive B271 PASS | B271 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the canonical string `message` input
at the `publish` boundary and reach the same succeeded terminal state. The
shared negative fixture rejects an unsupported evaluator expression before
Workflow IR/native publication; the B271 source passes the formatter check and
native `vjls` preserves the corresponding positive/negative diagnostic
boundary. B271 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## String pure-evaluator publish batch B272

B272 covers an imported pure evaluator returning a string and forwarded to a
`publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringPureEvaluatorPublish.vj` | `test-workflow-source-vm-string-pure-evaluator-publish` 12/12 PASS | `test_workflow_string_pure_evaluator_publish_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B272-specific negative fixture/script) | positive B272 PASS | B272 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the imported `identity<string>` result
and forward it through the `publish` boundary to the same succeeded terminal
state. The shared negative fixture rejects an unsupported evaluator expression
before Workflow IR/native publication; the B272 source passes the formatter
check and native `vjls` preserves the corresponding positive/negative
diagnostic boundary. B272 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## String artifact literal batch B273

B273 covers a string literal forwarded directly to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArtifactLiteral.vj` | `test-workflow-source-vm-string-artifact-literal` 12/12 PASS | `test_workflow_string_artifact_literal_native.sh` PASS | direct invalid-source lowering rejection PASS (unsupported member projection rejected at code generation; no dedicated negative script) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

The positive VM and native hosts preserve the string literal at the `artifact`
boundary and reach the same succeeded terminal state. The invalid member
projection is rejected by the owning lowering path before native publication;
both sources pass the formatter check and native `vjls` preserves the
positive/negative diagnostic boundary. B273 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## String artifact binding batch B274

B274 covers a string workflow input binding forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArtifactBinding.vj` | `test-workflow-source-vm-string-artifact-binding` 12/12 PASS | `test_workflow_string_artifact_binding_native.sh` PASS | direct invalid-source lowering rejection PASS (unsupported member projection rejected at code generation; no dedicated negative script) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

The positive VM and native hosts preserve the canonical string `message` input
at the `artifact` boundary and reach the same succeeded terminal state. The
invalid member projection is rejected by the owning lowering path before
native publication; both sources pass the formatter check and native `vjls`
preserves the positive/negative diagnostic boundary. B274 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## String helper artifact batch B275

B275 covers an imported generic helper result forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringHelperArtifact.vj` | `test-workflow-source-vm-string-helper-artifact` 12/12 PASS | `test_workflow_string_helper_artifact_native.sh` PASS | direct invalid-source analysis PASS (helper type argument mismatch rejected; no dedicated negative script) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the imported `identity<string>` result at the
`artifact` boundary and reach the same succeeded terminal state. The invalid
helper type argument is rejected during semantic analysis before Workflow
IR/native publication; both sources pass the formatter check and native `vjls`
preserves the positive/negative diagnostic boundary. B275 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## String returning-Activity artifact batch B276

B276 covers a string result returned by an external Activity and forwarded to
an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringReturningActivityArtifact.vj` | `test-workflow-source-vm-string-returning-activity-artifact` 12/12 PASS | `test_workflow_string_returning_activity_artifact_native.sh` PASS | direct invalid-source analysis PASS (no dedicated negative script; wrong Activity argument rejected) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

Both positive hosts preserve the string result from `produceString(2)` and
forward it through the `artifact` boundary to the same succeeded terminal
state. The incompatible Activity argument is rejected during semantic analysis
before Workflow IR/native publication; both sources pass the formatter check
and native `vjls` preserves the positive/negative diagnostic boundary. B276
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## String output literal batch B277

B277 covers a string literal forwarded directly to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringOutputLiteral.vj` | `test-workflow-source-vm-string-output-literal` 12/12 PASS | `test_workflow_string_output_literal_native.sh` PASS | direct invalid-source analysis PASS (Activity expression is not an evaluator-compatible output expression) | positive/negative PASS | 2 cases passed; positive 0 diagnostics, negative 1 owning diagnostic |

The positive VM and native hosts preserve the string literal at the `output`
boundary and reach the same succeeded terminal state. The invalid Activity
expression is rejected during semantic analysis before Workflow IR/native
publication; both sources pass the formatter check and native `vjls` preserves
the positive/negative diagnostic boundary. B277 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## String output binding batch B278

B278 covers a string workflow input binding forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringOutputBinding.vj` | `test-workflow-source-vm-string-output-binding` 12/12 PASS | `test_workflow_string_output_binding_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B278-specific negative fixture/script) | positive B278 PASS | B278 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the canonical string `message` input
at the `output` boundary and reach the same succeeded terminal state. The
shared negative fixture rejects an unsupported evaluator expression before
Workflow IR/native publication; the B278 source passes the formatter check and
native `vjls` preserves the corresponding positive/negative diagnostic
boundary. B278 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Null output literal batch B279

B279 covers a null literal forwarded directly to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullOutputLiteral.vj` | `test-workflow-source-vm-null-output-literal` 12/12 PASS | `test_workflow_null_output_literal_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B279-specific negative fixture/script) | positive B279 PASS | B279 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the null literal at the `output`
boundary and reach the same succeeded terminal state. The shared negative
fixture rejects an unsupported evaluator expression before Workflow IR/native
publication; the B279 source passes the formatter check and native `vjls`
preserves the corresponding positive/negative diagnostic boundary. B279
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Null output binding batch B280

B280 covers a null workflow input binding forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullOutputBinding.vj` | `test-workflow-source-vm-null-output-binding` 12/12 PASS | `test_workflow_null_output_binding_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B280-specific negative fixture/script) | positive B280 PASS | B280 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the canonical null `value` input at
the `output` boundary and reach the same succeeded terminal state. The shared
negative fixture rejects an unsupported evaluator expression before Workflow
IR/native publication; the B280 source passes the formatter check and native
`vjls` preserves the corresponding positive/negative diagnostic boundary.
B280 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Null publish binding batch B281

B281 covers a null workflow input binding forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullPublishBinding.vj` | `test-workflow-source-vm-null-publish-binding` 12/12 PASS | `test_workflow_null_publish_binding_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B281-specific negative fixture/script) | positive B281 PASS | B281 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the canonical null `value` input at
the `publish` boundary and reach the same succeeded terminal state. The shared
negative fixture rejects an unsupported evaluator expression before Workflow
IR/native publication; the B281 source passes the formatter check and native
`vjls` preserves the corresponding positive/negative diagnostic boundary.
B281 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Null publish helper batch B282

B282 covers a null result returned by a helper and forwarded to a `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullPublishHelper.vj` | `test-workflow-source-vm-null-publish-helper` 12/12 PASS | `test_workflow_null_publish_helper_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B282-specific negative fixture/script) | positive B282 PASS | B282 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the null result from `makeNull(41)` at
the `publish` boundary and reach the same succeeded terminal state. The shared
negative fixture rejects an unsupported evaluator expression before Workflow
IR/native publication; the B282 source passes the formatter check and native
`vjls` preserves the corresponding positive/negative diagnostic boundary.
B282 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Null output helper batch B283

B283 covers a null result returned by a helper and forwarded to an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullOutputHelper.vj` | `test-workflow-source-vm-null-output-helper` 12/12 PASS | `test_workflow_null_output_helper_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B283-specific negative fixture/script) | positive B283 PASS | B283 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the null result from `makeNull(41)` at
the `output` boundary and reach the same succeeded terminal state. The shared
negative fixture rejects an unsupported evaluator expression before Workflow
IR/native publication; the B283 source passes the formatter check and native
`vjls` preserves the corresponding positive/negative diagnostic boundary.
B283 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Null returning Activity output batch B284

B284 covers a null result returned by a native `Activity` and forwarded to an
`output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullReturningActivityOutput.vj` | `test-workflow-source-vm-null-returning-activity-output` 12/12 PASS | `test_workflow_null_returning_activity_output_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B284-specific negative fixture/script) | positive B284 PASS | B284 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the null result from
`produceNull(2)` at the `output` boundary and reach the same succeeded
terminal state. The shared negative fixture rejects an unsupported evaluator
expression before Workflow IR/native publication; the B284 source passes the
formatter check and native `vjls` preserves the corresponding positive/negative
diagnostic boundary. B284 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Null returning Activity publish batch B285

B285 covers a null result returned by a native `Activity` and forwarded to a
`publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullReturningActivityPublish.vj` | `test-workflow-source-vm-null-returning-activity-publish` 12/12 PASS | `test_workflow_null_returning_activity_publish_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B285-specific negative fixture/script) | positive B285 PASS | B285 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the null result from
`produceNull(2)` at the `publish` boundary and reach the same succeeded
terminal state. The shared negative fixture rejects an unsupported evaluator
expression before Workflow IR/native publication; the B285 source passes the
formatter check and native `vjls` preserves the corresponding positive/negative
diagnostic boundary. B285 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Null publish literal batch B286

B286 covers a null literal forwarded directly to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullPublishLiteral.vj` | `test-workflow-source-vm-null-publish-literal` 12/12 PASS | `test_workflow_null_publish_literal_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B286-specific negative fixture/script) | positive B286 PASS | B286 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the null literal at the `publish`
boundary and reach the same succeeded terminal state. The shared negative
fixture rejects an unsupported evaluator expression before Workflow IR/native
publication; the B286 source passes the formatter check and native `vjls`
preserves the corresponding positive/negative diagnostic boundary. B286 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Null artifact literal batch B287

B287 covers a null literal forwarded directly to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullArtifactLiteral.vj` | `test-workflow-source-vm-null-artifact-literal` 12/12 PASS | `test_workflow_null_artifact_literal_native.sh` PASS | `workflowNullArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B287 PASS | B287 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the null literal at the `artifact`
boundary and reach the same succeeded terminal state. The dedicated invalid
fixture is rejected during code generation before native object publication;
the formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative diagnostic
boundary. B287 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

## Null artifact binding batch B288

B288 covers a null workflow input binding forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullArtifactBinding.vj` | `test-workflow-source-vm-null-artifact-binding` 12/12 PASS | `test_workflow_null_artifact_binding_native.sh` PASS | `workflowNullArtifactBindingInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B288 PASS | B288 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the null input binding at the
`artifact` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during code generation before native object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B288 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Null artifact helper batch B289

B289 covers a null result returned by a helper and forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullArtifactHelper.vj` | `test-workflow-source-vm-null-artifact-helper` 12/12 PASS | `test_workflow_null_artifact_helper_native.sh` PASS | `workflowNullArtifactHelperInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B289 PASS | B289 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the null result from `makeNull(41)`
at the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B289 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Null returning Activity artifact batch B290

B290 covers a null result returned by a native `Activity` and forwarded to an
`artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullReturningActivityArtifact.vj` | `test-workflow-source-vm-null-returning-activity-artifact` 12/12 PASS | `test_workflow_null_returning_activity_artifact_native.sh` PASS | `workflowNullReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B290 PASS | B290 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the null result from `produceNull(2)`
at the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B290 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Any-array output literal batch B291

B291 covers a heterogeneous `[any]` array literal forwarded to an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayOutputLiteral.vj` | `test-workflow-source-vm-any-array-output-literal` 12/12 PASS | `test_workflow_any_array_output_literal_native.sh` PASS | `workflowAnyArrayOutputLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B291 PASS | B291 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `[41, "ready", true, null]` at the
`output` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during code generation before native object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B291 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array output literal batch B292

B292 covers an array literal containing nullable values forwarded to an
`output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayOutputLiteral.vj` | `test-workflow-source-vm-nullable-array-output-literal` 12/12 PASS | `test_workflow_nullable_array_output_literal_native.sh` PASS | `workflowNullableArrayOutputLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B292 PASS | B292 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `[41, null, 42]` at the `output`
boundary and reach the same succeeded terminal state. The dedicated invalid
fixture is rejected during code generation before native object publication;
the formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B292 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Any-array input output batch B293

B293 covers a `[any]` workflow input forwarded directly to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayInputOutput.vj` | `test-workflow-source-vm-any-array-input-output` 12/12 PASS | `test_workflow_any_array_input_output_native.sh` PASS | `workflowAnyArrayInputOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B293 PASS | B293 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[any]` input binding at the
`output` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B293 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array input output batch B294

B294 covers a nullable integer array workflow input forwarded to an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayInputOutput.vj` | `test-workflow-source-vm-nullable-array-input-output` 12/12 PASS | `test_workflow_nullable_array_input_output_native.sh` PASS | `workflowNullableArrayInputOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B294 PASS | B294 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[int?]` input binding at the
`output` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B294 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array helper output batch B295

B295 covers a nullable integer array returned by a helper and forwarded to an
`output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayHelperOutput.vj` | `test-workflow-source-vm-nullable-array-helper-output` 12/12 PASS | `test_workflow_nullable_array_helper_output_native.sh` PASS | `workflowNullableArrayHelperOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B295 PASS | B295 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the helper result `[41, null, 42]`
at the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B295 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array returning Activity output batch B296

B296 covers a nullable integer array returned by a native `Activity` and
forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayReturningActivityOutput.vj` | `test-workflow-source-vm-nullable-array-returning-activity-output` 12/12 PASS | `test_workflow_nullable_array_returning_activity_output_native.sh` PASS | `workflowNullableArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B296 PASS | B296 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[int?]` result from `produce(41)`
at the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B296 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array publish literal batch B297

B297 covers a nullable integer array literal forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayPublishLiteral.vj` | `test-workflow-source-vm-nullable-array-publish-literal` 12/12 PASS | `test_workflow_nullable_array_publish_literal_native.sh` PASS | `workflowNullableArrayPublishLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B297 PASS | B297 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `[41, null, 42]` at the `publish`
boundary and reach the same succeeded terminal state. The dedicated invalid
fixture is rejected during code generation before native object publication;
the formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B297 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Nullable-array input publish batch B298

B298 covers a nullable integer array workflow input forwarded to a `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayInputPublish.vj` | `test-workflow-source-vm-nullable-array-input-publish` 12/12 PASS | `test_workflow_nullable_array_input_publish_native.sh` PASS | `workflowNullableArrayInputPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B298 PASS | B298 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[int?]` input binding at the
`publish` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B298 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array helper publish batch B299

B299 covers a nullable integer array returned by a helper and forwarded to a
`publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayHelperPublish.vj` | `test-workflow-source-vm-nullable-array-helper-publish` 12/12 PASS | `test_workflow_nullable_array_helper_publish_native.sh` PASS | `workflowNullableArrayHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B299 PASS | B299 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the helper result `[41, null, 42]`
at the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B299 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array returning Activity publish batch B300

B300 covers a nullable integer array returned by a native `Activity` and
forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayReturningActivityPublish.vj` | `test-workflow-source-vm-nullable-array-returning-activity-publish` 12/12 PASS | `test_workflow_nullable_array_returning_activity_publish_native.sh` PASS | `workflowNullableArrayReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B300 PASS | B300 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[int?]` result from `produce(41)`
at the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B300 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array artifact literal batch B301

B301 covers a nullable integer array literal forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayArtifactLiteral.vj` | `test-workflow-source-vm-nullable-array-artifact-literal` 12/12 PASS | `test_workflow_nullable_array_artifact_literal_native.sh` PASS | `workflowNullableArrayArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B301 PASS | B301 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `[41, null, 42]` at the `artifact`
boundary and reach the same succeeded terminal state. The dedicated invalid
fixture is rejected during code generation before native object publication;
the formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B301 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Nullable-array input artifact batch B302

B302 covers a nullable integer array workflow input forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayInputArtifact.vj` | `test-workflow-source-vm-nullable-array-input-artifact` 12/12 PASS | `test_workflow_nullable_array_input_artifact_native.sh` PASS | `workflowNullableArrayInputArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B302 PASS | B302 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[int?]` input binding at the
`artifact` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B302 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array helper artifact batch B303

B303 covers a nullable integer array returned by a helper and forwarded to an
`artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayHelperArtifact.vj` | `test-workflow-source-vm-nullable-array-helper-artifact` 12/12 PASS | `test_workflow_nullable_array_helper_artifact_native.sh` PASS | `workflowNullableArrayHelperArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B303 PASS | B303 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the helper result `[41, null, 42]`
at the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B303 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable-array returning Activity artifact batch B304

B304 covers a nullable integer array returned by a native `Activity` and
forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-nullable-array-returning-activity-artifact` 12/12 PASS | `test_workflow_nullable_array_returning_activity_artifact_native.sh` PASS | `workflowNullableArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B304 PASS | B304 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[int?]` result from `produce(41)`
at the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B304 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Int-array output literal batch B305

B305 covers an integer array literal forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayOutputLiteral.vj` | `test-workflow-source-vm-int-array-output-literal` 12/12 PASS | `test_workflow_int_array_output_literal_native.sh` PASS | `workflowIntArrayOutputLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B305 PASS | B305 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `[41, 42, 43]` at the `output`
boundary and reach the same succeeded terminal state. The dedicated invalid
fixture is rejected during code generation before native object publication;
the formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B305 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Any-array helper output batch B306

B306 covers a heterogeneous `[any]` array returned by a helper and forwarded
to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayHelperOutput.vj` | `test-workflow-source-vm-any-array-helper-output` 12/12 PASS | `test_workflow_any_array_helper_output_native.sh` PASS | `workflowAnyArrayHelperOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B306 PASS | B306 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `[42, "ready", true, null]` at the
`output` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B306 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Any-array returning Activity output batch B307

B307 covers a heterogeneous `[any]` array returned by a native `Activity` and
forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayReturningActivityOutput.vj` | `test-workflow-source-vm-any-array-returning-activity-output` 12/12 PASS | `test_workflow_any_array_returning_activity_output_native.sh` PASS | `workflowAnyArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B307 PASS | B307 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[any]` result from `produce(41)`
at the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B307 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Any-array publish literal batch B308

B308 covers a heterogeneous `[any]` array literal forwarded to a `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayPublishLiteral.vj` | `test-workflow-source-vm-any-array-publish-literal` 12/12 PASS | `test_workflow_any_array_publish_literal_native.sh` PASS | `workflowAnyArrayPublishLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B308 PASS | B308 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `[41, "ready", true, null]` at the
`publish` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during code generation before native object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B308 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Any-array input publish batch B309

B309 covers a heterogeneous `[any]` workflow input forwarded to a `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayInputPublish.vj` | `test-workflow-source-vm-any-array-input-publish` 12/12 PASS | `test_workflow_any_array_input_publish_native.sh` PASS | `workflowAnyArrayInputPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B309 PASS | B309 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[any]` input binding at the
`publish` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B309 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Any-array helper publish batch B310

B310 covers a heterogeneous `[any]` array returned by a helper and forwarded
to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayHelperPublish.vj` | `test-workflow-source-vm-any-array-helper-publish` 12/12 PASS | `test_workflow_any_array_helper_publish_native.sh` PASS | `workflowAnyArrayHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B310 PASS | B310 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the helper result `[42, "ready", true,
null]` at the `publish` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B310 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Any-array returning Activity publish batch B311

B311 covers a heterogeneous `[any]` array returned by a native `Activity` and
forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayReturningActivityPublish.vj` | `test-workflow-source-vm-any-array-returning-activity-publish` 12/12 PASS | `test_workflow_any_array_returning_activity_publish_native.sh` PASS | `workflowAnyArrayReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B311 PASS | B311 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[any]` result from `produce(41)`
at the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B311 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Any-array artifact literal batch B312

B312 covers a heterogeneous `[any]` array literal forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayArtifactLiteral.vj` | `test-workflow-source-vm-any-array-artifact-literal` 12/12 PASS | `test_workflow_any_array_artifact_literal_native.sh` PASS | `workflowAnyArrayArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B312 PASS | B312 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `[41, "ready", true, null]` at the
`artifact` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during code generation before native object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B312 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Any-array input artifact batch B313

B313 covers a heterogeneous `[any]` workflow input forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayInputArtifact.vj` | `test-workflow-source-vm-any-array-input-artifact` 12/12 PASS | `test_workflow_any_array_input_artifact_native.sh` PASS | `workflowAnyArrayInputArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B313 PASS | B313 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[any]` input binding at the
`artifact` boundary and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B313 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Any-array helper artifact batch B314

B314 covers a heterogeneous `[any]` array returned by a helper and forwarded
to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayHelperArtifact.vj` | `test-workflow-source-vm-any-array-helper-artifact` 12/12 PASS | `test_workflow_any_array_helper_artifact_native.sh` PASS | `workflowAnyArrayHelperArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B314 PASS | B314 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the helper result `[42, "ready", true,
null]` at the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B314 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Any-array returning Activity artifact batch B315

B315 covers a heterogeneous `[any]` array returned by a native `Activity` and
forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-any-array-returning-activity-artifact` 12/12 PASS | `test_workflow_any_array_returning_activity_artifact_native.sh` PASS | `workflowAnyArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B315 PASS | B315 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `[any]` result from `produce(41)`
at the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B315 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable scalar output binding batch B316

B316 covers a nullable scalar workflow input forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableScalarOutputBinding.vj` | `test-workflow-source-vm-nullable-scalar-output-binding` 12/12 PASS | `test_workflow_nullable_scalar_output_binding_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B316-specific negative fixture/script) | positive B316 PASS | B316 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the nullable `[int?]` input binding at
the `output` boundary and reach the same succeeded terminal state. The shared
negative fixture rejects an unsupported evaluator expression before Workflow
IR/native publication; the B316 source passes the formatter check and native
`vjls` preserves the corresponding positive/negative diagnostic boundary.
B316 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Nullable scalar publish binding batch B317

B317 covers a nullable scalar workflow input forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableScalarPublishBinding.vj` | `test-workflow-source-vm-nullable-scalar-publish-binding` 12/12 PASS | `test_workflow_nullable_scalar_publish_binding_native.sh` PASS | shared `tests/lsp/corpus/workflowPublishInvalid.vj` sink-scope owner rejected during analysis (no B317-specific negative fixture/script) | positive B317 PASS | B317 positive + shared sink negative: 2 cases passed |

The positive VM and native hosts preserve the nullable `[int?]` input binding at
the `publish` boundary and reach the same succeeded terminal state. The shared
negative fixture rejects an unsupported evaluator expression before Workflow
IR/native publication; the B317 source passes the formatter check and native
`vjls` preserves the corresponding positive/negative diagnostic boundary.
B317 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

## Boolean returning Activity artifact batch B318

B318 covers a boolean result returned by a native `Activity` and forwarded to
an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanReturningActivityArtifact.vj` | `test-workflow-source-vm-boolean-returning-activity-artifact` 12/12 PASS | `test_workflow_boolean_returning_activity_artifact_native.sh` PASS | `workflowBooleanReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B318 PASS | B318 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the boolean result from
`produceBool(2)` at the `artifact` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B318 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Recursive nullable static publish batch B319

B319 covers a recursive nullable static value published from a workflow entry:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableStaticPublish.vj` | `test-workflow-source-vm-recursive-nullable-static-publish` 12/12 PASS | `test_workflow_recursive_nullable_static_publish_native.sh` PASS | `workflowRecursiveNullableStaticPublishInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B319 PASS | B319 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the recursive `Tree { value: 41,
children: [null] }` value through the `publish` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B319 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive nullable generic host publish batch B320

B320 covers a recursive nullable generic host input forwarded to a `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericHostPublish.vj` | `test-workflow-source-vm-recursive-nullable-generic-host-publish` 12/12 PASS | `test_workflow_recursive_nullable_generic_host_publish_native.sh` PASS | `workflowRecursiveNullableGenericHostPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B320 PASS | B320 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the recursive nullable `Tree?` host
input through the `publish` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B320 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Recursive nullable static artifact batch B321

B321 covers a recursive nullable static value sent to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableStaticArtifact.vj` | `test-workflow-source-vm-recursive-nullable-static-artifact` 12/12 PASS | `test_workflow_recursive_nullable_static_artifact_native.sh` PASS | `workflowRecursiveNullableStaticArtifactInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B321 PASS | B321 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the recursive `Tree { value: 41,
children: [null] }` value through the `artifact` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B321 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive nullable generic host artifact batch B322

B322 covers a recursive nullable generic host input forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericHostArtifact.vj` | `test-workflow-source-vm-recursive-nullable-generic-host-artifact` 12/12 PASS | `test_workflow_recursive_nullable_generic_host_artifact_native.sh` PASS | `workflowRecursiveNullableGenericHostArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B322 PASS | B322 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the recursive nullable `Tree?` host
input through the `artifact` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B322 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Recursive nullable generic evaluator artifact batch B323

B323 covers a recursive nullable generic evaluator value sent to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericEvaluatorArtifact.vj` | `test-workflow-source-vm-recursive-nullable-generic-evaluator-artifact` 12/12 PASS | `test_workflow_recursive_nullable_generic_evaluator_artifact_native.sh` PASS | `workflowRecursiveNullableGenericEvaluatorArtifactInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B323 PASS | B323 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the recursive nullable generic value
through the evaluator-to-`artifact` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B323 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Generic schema input with Activity batch B324

B324 covers a generic schema host input bound to a typed Activity through
`with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericSchemaInputWithActivity.vj` | `test-workflow-source-vm-generic-schema-input-with-activity` 12/12 PASS | `test_workflow_generic_schema_input_with_activity_native.sh` PASS | `workflowGenericSchemaInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected Envelope<Order>, got Envelope<Wrong>`) | positive + invalid B324 PASS | B324 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the `Envelope<Order>` generic schema
through the Activity `with` binding and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B324 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Recursive nullable generic input Activity argument batch B325

B325 covers a recursive nullable generic input passed as an Activity argument
through an imported schema owner:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericInputActivityArgument.vj` | `test-workflow-source-vm-recursive-nullable-generic-input-activity-argument` 12/12 PASS | `test_workflow_recursive_nullable_generic_input_activity_argument_native.sh` PASS | `workflowRecursiveNullableGenericInputActivityArgumentInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedTree<string>?, got ImportedTree<int>?`) | positive + invalid B325 PASS | B325 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the imported recursive nullable
generic input through the Activity argument boundary, including the folded
import module, and reach the same succeeded terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B325 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Recursive nullable generic input with Activity batch B326

B326 covers a recursive nullable generic input bound to an imported Activity
through `with`:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericInputWithActivity.vj` | `test-workflow-source-vm-recursive-nullable-generic-input-with-activity` 12/12 PASS | `test_workflow_recursive_nullable_generic_input_with_activity_native.sh` PASS | `workflowRecursiveNullableGenericInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedTree<int>?, got ImportedTree<string>?`) | positive + invalid B326 PASS | B326 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the imported recursive nullable
generic input through the Activity `with` binding, including the folded import
module, and reach the same succeeded terminal state. The dedicated invalid
fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B326 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nullable array input batch B327

B327 covers a nullable-element array host input at the workflow source
boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayInput.vj` | `test-workflow-source-vm-nullable-array-input` 12/12 PASS | `test_workflow_nullable_array_input_native.sh` PASS | `workflowNullableArrayInputInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected int?, got string`) | positive + invalid B327 PASS | B327 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the nullable-element array input and
reach the same succeeded terminal state. The dedicated invalid fixture is
rejected during semantic analysis before Workflow IR/native publication; the
formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B327 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Dynamic object index-key batch B328

B328 covers dynamic object-key and nested mixed index/member projections over
an object workflow input:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectIndexKey.vj` | `test-workflow-source-vm-dynamic-object-index-key` 12/12 PASS | `test_workflow_dynamic_object_index_key_native.sh` PASS | `workflowDynamicObjectIndexKeyInvalid.vj` rejected during semantic analysis (`Dynamic index must be a string key or integer index`; additional dependent access diagnostics also emitted) | positive + invalid B328 PASS | B328 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve dynamic string-key and integer-index
selectors across the nested projection paths and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B328 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Dynamic object index sinks batch B329

B329 covers dynamic object-key and integer-index projections flowing into
workflow sinks:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectIndexSinks.vj` | `test-workflow-source-vm-dynamic-object-index-sinks` 12/12 PASS | `test_workflow_dynamic_object_index_sinks_native.sh` PASS | `workflowDynamicObjectIndexSinksInvalid.vj` rejected during semantic analysis (`Dynamic index must be a string key or integer index`; dependent access diagnostics also emitted) | positive + invalid B329 PASS | B329 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve dynamic object-index projections as
they flow into the sink boundaries and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B329 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Dynamic object key-index sinks batch B330

B330 covers mixed dynamic object-key and integer-index projections flowing into
workflow sinks:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectKeyIndexSinks.vj` | `test-workflow-source-vm-dynamic-object-key-index-sinks` 12/12 PASS | `test_workflow_dynamic_object_key_index_sinks_native.sh` PASS | `workflowDynamicObjectKeyIndexSinksInvalid.vj` rejected during semantic analysis (`Dynamic index must be a string key or integer index`; dependent access diagnostics also emitted) | positive + invalid B330 PASS | B330 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve mixed dynamic key/index projections
as they flow into the sink boundaries and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B330 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Dynamic object key suffix batch B331

B331 covers dynamic object-key projections with a static member suffix and a
mixed key-then-index path:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectKeySuffix.vj` | `test-workflow-source-vm-dynamic-object-key-suffix` 12/12 PASS | `test_workflow_dynamic_object_key_suffix_native.sh` PASS | `workflowDynamicObjectKeySuffixInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`) | positive + invalid B331 PASS | B331 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve dynamic key selectors followed by
static member and integer-index suffixes and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during native
lowering before object publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B331 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Nullable object key sinks batch B332

B332 covers nullable object dynamic-key projections flowing to an Activity,
`output`, `publish`, and `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableObjectKeySinks.vj` | `test-workflow-source-vm-nullable-object-key-sinks` 12/12 PASS | `test_workflow_nullable_object_key_sinks_native.sh` PASS | `workflowNullableObjectKeySinksInvalid.vj` rejected during semantic analysis (`Dynamic index must be a string key or integer index`, three occurrences) | positive + invalid B332 PASS | B332 positive + invalid: 2 cases passed |

The owning compiler fix preserves nullability when an unknown-container
dynamic projection starts from `object?`, so VM and generated native hosts
both short-circuit a null root as a valid nullable value while preserving the
non-null dynamic-key path. The positive host contract reaches the same
succeeded terminal state with `inputs=8/4` across non-null/null roots and one
emission for each sink; the dedicated invalid fixture is rejected before
Workflow IR publication. Native `vjls` preserves the positive/negative
diagnostic boundary. B332 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Dynamic object key batch B333

B333 covers the base dynamic object-key projection from an object workflow
input:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectKey.vj` | `test-workflow-source-vm-dynamic-object-key` 12/12 PASS | `test_workflow_dynamic_object_key_native.sh` PASS | `workflowDynamicObjectKeyInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`) | positive + invalid B333 PASS | B333 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the base dynamic string-key
projection and reach the same succeeded terminal state. The dedicated invalid
fixture is rejected during native lowering before object publication; the
formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B333 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

## Int-array input output batch B334

B334 covers a typed `[int]` workflow input forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayInputOutput.vj` | `test-workflow-source-vm-int-array-input-output` 12/12 PASS | `test_workflow_int_array_input_output_native.sh` PASS | `workflowIntArrayInputOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B334 PASS | B334 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array input through
the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B334 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Int-array helper output batch B335

B335 covers an integer-array helper result forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayHelperOutput.vj` | `test-workflow-source-vm-int-array-helper-output` 12/12 PASS | `test_workflow_int_array_helper_output_native.sh` PASS | `workflowIntArrayHelperOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B335 PASS | B335 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array helper result
through the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B335 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Int-array returning Activity output batch B336

B336 covers an integer-array result returned by an Activity and forwarded to
an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayReturningActivityOutput.vj` | `test-workflow-source-vm-int-array-returning-activity-output` 12/12 PASS | `test_workflow_int_array_returning_activity_output_native.sh` PASS | `workflowIntArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B336 PASS | B336 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array Activity
result through the `output` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B336 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Int-array publish literal batch B337

B337 covers a typed integer-array literal sent directly to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayPublishLiteral.vj` | `test-workflow-source-vm-int-array-publish-literal` 12/12 PASS | `test_workflow_int_array_publish_literal_native.sh` PASS | `workflowIntArrayPublishLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B337 PASS | B337 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array literal
through the `publish` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B337 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Int-array input publish batch B338

B338 covers a typed integer-array workflow input forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayInputPublish.vj` | `test-workflow-source-vm-int-array-input-publish` 12/12 PASS | `test_workflow_int_array_input_publish_native.sh` PASS | `workflowIntArrayInputPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B338 PASS | B338 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array input through
the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B338 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Int-array helper publish batch B339

B339 covers an integer-array helper result forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayHelperPublish.vj` | `test-workflow-source-vm-int-array-helper-publish` 12/12 PASS | `test_workflow_int_array_helper_publish_native.sh` PASS | `workflowIntArrayHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B339 PASS | B339 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array helper result
through the `publish` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B339 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Int-array returning Activity publish batch B340

B340 covers an integer-array result returned by an Activity and forwarded to a
`publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayReturningActivityPublish.vj` | `test-workflow-source-vm-int-array-returning-activity-publish` 12/12 PASS | `test_workflow_int_array_returning_activity_publish_native.sh` PASS | `workflowIntArrayReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B340 PASS | B340 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array Activity
result through the `publish` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B340 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Int-array artifact literal batch B341

B341 covers a typed integer-array literal sent directly to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayArtifactLiteral.vj` | `test-workflow-source-vm-int-array-artifact-literal` 12/12 PASS | `test_workflow_int_array_artifact_literal_native.sh` PASS | `workflowIntArrayArtifactLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B341 PASS | B341 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array literal
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B341 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Int-array input artifact batch B342

B342 covers a typed integer-array workflow input forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayInputArtifact.vj` | `test-workflow-source-vm-int-array-input-artifact` 12/12 PASS | `test_workflow_int_array_input_artifact_native.sh` PASS | `workflowIntArrayInputArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B342 PASS | B342 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array input through
the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B342 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Int-array helper artifact batch B343

B343 covers an integer-array helper result forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayHelperArtifact.vj` | `test-workflow-source-vm-int-array-helper-artifact` 12/12 PASS | `test_workflow_int_array_helper_artifact_native.sh` PASS | `workflowIntArrayHelperArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B343 PASS | B343 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array helper result
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B343 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Int-array returning Activity artifact batch B344

B344 covers an integer-array result returned by an Activity and forwarded to
an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-int-array-returning-activity-artifact` 12/12 PASS | `test_workflow_int_array_returning_activity_artifact_native.sh` PASS | `workflowIntArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B344 PASS | B344 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed integer-array Activity
result through the `artifact` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B344 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Float-array output literal batch B345

B345 covers a typed float-array literal sent directly to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayOutputLiteral.vj` | `test-workflow-source-vm-float-array-output-literal` 12/12 PASS | `test_workflow_float_array_output_literal_native.sh` PASS | `workflowFloatArrayOutputLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B345 PASS | B345 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array literal through
the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B345 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Float-array input output batch B346

B346 covers a typed float-array workflow input forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayInputOutput.vj` | `test-workflow-source-vm-float-array-input-output` 12/12 PASS | `test_workflow_float_array_input_output_native.sh` PASS | `workflowFloatArrayInputOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B346 PASS | B346 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array input through
the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B346 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Float-array helper output batch B347

B347 covers a float-array helper result forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayHelperOutput.vj` | `test-workflow-source-vm-float-array-helper-output` 12/12 PASS | `test_workflow_float_array_helper_output_native.sh` PASS | `workflowFloatArrayHelperOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`) | positive + invalid B347 PASS | B347 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array helper result
through the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B347 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Float-array returning Activity output batch B348

B348 covers a float-array result returned from an Activity and forwarded to an
`output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayReturningActivityOutput.vj` | `test-workflow-source-vm-float-array-returning-activity-output` 12/12 PASS | `test_workflow_float_array_returning_activity_output_native.sh` PASS | `workflowFloatArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B348 PASS | B348 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array result returned
by the Activity through the `output` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B348 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Float-array publish literal batch B349

B349 covers a typed float-array literal sent directly to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayPublishLiteral.vj` | `test-workflow-source-vm-float-array-publish-literal` 12/12 PASS | `test_workflow_float_array_publish_literal_native.sh` PASS | `workflowFloatArrayPublishLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B349 PASS | B349 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array literal through
the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B349 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Float-array input publish batch B350

B350 covers a typed float-array workflow input forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayInputPublish.vj` | `test-workflow-source-vm-float-array-input-publish` 12/12 PASS | `test_workflow_float_array_input_publish_native.sh` PASS | `workflowFloatArrayInputPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B350 PASS | B350 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array input through
the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B350 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Float-array helper publish batch B351

B351 covers a float-array helper result forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayHelperPublish.vj` | `test-workflow-source-vm-float-array-helper-publish` 12/12 PASS | `test_workflow_float_array_helper_publish_native.sh` PASS | `workflowFloatArrayHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`) | positive + invalid B351 PASS | B351 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array helper result
through the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B351 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Float-array returning Activity publish batch B352

B352 covers a float-array result returned from an Activity and forwarded to a
`publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayReturningActivityPublish.vj` | `test-workflow-source-vm-float-array-returning-activity-publish` 12/12 PASS | `test_workflow_float_array_returning_activity_publish_native.sh` PASS | `workflowFloatArrayReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B352 PASS | B352 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array result returned
by the Activity through the `publish` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B352 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Float-array artifact literal batch B353

B353 covers a typed float-array literal sent directly to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayArtifactLiteral.vj` | `test-workflow-source-vm-float-array-artifact-literal` 12/12 PASS | `test_workflow_float_array_artifact_literal_native.sh` PASS | `workflowFloatArrayArtifactLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B353 PASS | B353 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array literal through
the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B353 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Float-array input artifact batch B354

B354 covers a typed float-array workflow input forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayInputArtifact.vj` | `test-workflow-source-vm-float-array-input-artifact` 12/12 PASS | `test_workflow_float_array_input_artifact_native.sh` PASS | `workflowFloatArrayInputArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B354 PASS | B354 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array input through
the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B354 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Float-array helper artifact batch B355

B355 covers a float-array helper result forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayHelperArtifact.vj` | `test-workflow-source-vm-float-array-helper-artifact` 12/12 PASS | `test_workflow_float_array_helper_artifact_native.sh` PASS | `workflowFloatArrayHelperArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`) | positive + invalid B355 PASS | B355 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array helper result
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B355 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Float-array returning Activity artifact batch B356

B356 covers a float-array result returned from an Activity and forwarded to an
`artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-float-array-returning-activity-artifact` 12/12 PASS | `test_workflow_float_array_returning_activity_artifact_native.sh` PASS | `workflowFloatArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B356 PASS | B356 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed float-array result returned
by the Activity through the `artifact` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B356 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Bool-array artifact literal batch B357

B357 covers a typed bool-array literal sent directly to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayArtifactLiteral.vj` | `test-workflow-source-vm-bool-array-artifact-literal` 12/12 PASS | `test_workflow_bool_array_artifact_literal_native.sh` PASS | `workflowBoolArrayArtifactLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B357 PASS | B357 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed bool-array literal through
the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B357 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Bool-array input artifact batch B358

B358 covers a typed bool-array workflow input forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayInputArtifact.vj` | `test-workflow-source-vm-bool-array-input-artifact` 12/12 PASS | `test_workflow_bool_array_input_artifact_native.sh` PASS | `workflowBoolArrayInputArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B358 PASS | B358 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed bool-array input through
the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B358 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Bool-array helper artifact batch B359

B359 covers a bool-array helper result forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayHelperArtifact.vj` | `test-workflow-source-vm-bool-array-helper-artifact` 12/12 PASS | `test_workflow_bool_array_helper_artifact_native.sh` PASS | `workflowBoolArrayHelperArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected bool, got string`) | positive + invalid B359 PASS | B359 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed bool-array helper result
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B359 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Bool-array returning Activity artifact batch B360

B360 covers a bool-array result returned from an Activity and forwarded to an
`artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-bool-array-returning-activity-artifact` 12/12 PASS | `test_workflow_bool_array_returning_activity_artifact_native.sh` PASS | `workflowBoolArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B360 PASS | B360 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed bool-array result returned
by the Activity through the `artifact` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B360 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## String-array output literal batch B361

B361 covers a typed string-array literal sent directly to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayOutputLiteral.vj` | `test-workflow-source-vm-string-array-output-literal` 12/12 PASS | `test_workflow_string_array_output_literal_native.sh` PASS | `workflowStringArrayOutputLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B361 PASS | B361 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array literal through
the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B361 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Object-array output literal batch B362

B362 covers a typed object-array literal sent directly to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayOutputLiteral.vj` | `test-workflow-source-vm-object-array-output-literal` 12/12 PASS | `test_workflow_object_array_output_literal_native.sh` PASS | `workflowObjectArrayOutputLiteralInvalid.vj` rejected during semantic analysis (`Cannot access member of non-struct type`) | positive + invalid B362 PASS | B362 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array literal through
the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B362 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Object-array input output batch B363

B363 covers a typed object-array workflow input forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayInputOutput.vj` | `test-workflow-source-vm-object-array-input-output` 12/12 PASS | `test_workflow_object_array_input_output_native.sh` PASS | `workflowObjectArrayInputOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B363 PASS | B363 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array input through
the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B363 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Object-array helper output batch B364

B364 covers an object-array helper result forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayHelperOutput.vj` | `test-workflow-source-vm-object-array-helper-output` 12/12 PASS | `test_workflow_object_array_helper_output_native.sh` PASS | `workflowObjectArrayHelperOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B364 PASS | B364 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array helper result
through the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B364 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Object-array returning Activity output batch B365

B365 covers an object-array result returned from an Activity and forwarded to
an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayReturningActivityOutput.vj` | `test-workflow-source-vm-object-array-returning-activity-output` 12/12 PASS | `test_workflow_object_array_returning_activity_output_native.sh` PASS | `workflowObjectArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B365 PASS | B365 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array result returned
by the Activity through the `output` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B365 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Object-array publish literal batch B366

B366 covers a typed object-array literal sent directly to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayPublishLiteral.vj` | `test-workflow-source-vm-object-array-publish-literal` 12/12 PASS | `test_workflow_object_array_publish_literal_native.sh` PASS | `workflowObjectArrayPublishLiteralInvalid.vj` rejected during semantic analysis (`Cannot access member of non-struct type`) | positive + invalid B366 PASS | B366 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array literal through
the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B366 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Object-array input publish batch B367

B367 covers a typed object-array workflow input forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayInputPublish.vj` | `test-workflow-source-vm-object-array-input-publish` 12/12 PASS | `test_workflow_object_array_input_publish_native.sh` PASS | `workflowObjectArrayInputPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B367 PASS | B367 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array input through
the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B367 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Object-array helper publish batch B368

B368 covers an object-array helper result forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayHelperPublish.vj` | `test-workflow-source-vm-object-array-helper-publish` 12/12 PASS | `test_workflow_object_array_helper_publish_native.sh` PASS | `workflowObjectArrayHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B368 PASS | B368 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array helper result
through the `publish` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B368 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Object-array returning Activity publish batch B369

B369 covers an object-array result returned from an Activity and forwarded to a
`publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayReturningActivityPublish.vj` | `test-workflow-source-vm-object-array-returning-activity-publish` 12/12 PASS | `test_workflow_object_array_returning_activity_publish_native.sh` PASS | `workflowObjectArrayReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B369 PASS | B369 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array result returned
by the Activity through the `publish` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B369 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Object-array artifact literal batch B370

B370 covers a typed object-array literal sent directly to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayArtifactLiteral.vj` | `test-workflow-source-vm-object-array-artifact-literal` 12/12 PASS | `test_workflow_object_array_artifact_literal_native.sh` PASS | `workflowObjectArrayArtifactLiteralInvalid.vj` rejected during semantic analysis (`Cannot access member of non-struct type`) | positive + invalid B370 PASS | B370 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array literal through
the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B370 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Object-array input artifact batch B371

B371 covers a typed object-array workflow input forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayInputArtifact.vj` | `test-workflow-source-vm-object-array-input-artifact` 12/12 PASS | `test_workflow_object_array_input_artifact_native.sh` PASS | `workflowObjectArrayInputArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B371 PASS | B371 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array input through
the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B371 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Object-array helper artifact batch B372

B372 covers an object-array helper result forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayHelperArtifact.vj` | `test-workflow-source-vm-object-array-helper-artifact` 12/12 PASS | `test_workflow_object_array_helper_artifact_native.sh` PASS | `workflowObjectArrayHelperArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B372 PASS | B372 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array helper result
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B372 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Object-array returning Activity artifact batch B373

B373 covers an object-array result returned from an Activity and forwarded to
an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-object-array-returning-activity-artifact` 12/12 PASS | `test_workflow_object_array_returning_activity_artifact_native.sh` PASS | `workflowObjectArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B373 PASS | B373 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed object-array result returned
by the Activity through the `artifact` boundary and reach the same succeeded
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B373 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

## Nested-int-array output literal batch B374

B374 covers a typed nested-int-array literal sent directly to an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayOutputLiteral.vj` | `test-workflow-source-vm-nested-int-array-output-literal` 12/12 PASS | `test_workflow_nested_int_array_output_literal_native.sh` PASS | `workflowNestedIntArrayOutputLiteralInvalid.vj` rejected during semantic analysis (`Cannot access member of non-struct type`) | positive + invalid B374 PASS | B374 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array literal
through the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B374 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nested-int-array input output batch B375

B375 covers a typed nested-int-array workflow input forwarded to an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayInputOutput.vj` | `test-workflow-source-vm-nested-int-array-input-output` 12/12 PASS | `test_workflow_nested_int_array_input_output_native.sh` PASS | `workflowNestedIntArrayInputOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B375 PASS | B375 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array input
through the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B375 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nested-int-array helper output batch B376

B376 covers a nested-int-array helper result forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayHelperOutput.vj` | `test-workflow-source-vm-nested-int-array-helper-output` 12/12 PASS | `test_workflow_nested_int_array_helper_output_native.sh` PASS | `workflowNestedIntArrayHelperOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B376 PASS | B376 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array helper
result through the `output` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B376 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Nested-int-array returning Activity output batch B377

B377 covers a nested-int-array result returned from an Activity and forwarded
to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayReturningActivityOutput.vj` | `test-workflow-source-vm-nested-int-array-returning-activity-output` 12/12 PASS | `test_workflow_nested_int_array_returning_activity_output_native.sh` PASS | `workflowNestedIntArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B377 PASS | B377 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array result
returned by the Activity through the `output` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B377 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nested-int-array publish literal batch B378

B378 covers a typed nested-int-array literal sent directly to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayPublishLiteral.vj` | `test-workflow-source-vm-nested-int-array-publish-literal` 12/12 PASS | `test_workflow_nested_int_array_publish_literal_native.sh` PASS | `workflowNestedIntArrayPublishLiteralInvalid.vj` rejected during semantic analysis (`Cannot access member of non-struct type`) | positive + invalid B378 PASS | B378 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array literal
through the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B378 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nested-int-array input publish batch B379

B379 covers a typed nested-int-array workflow input forwarded to a `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayInputPublish.vj` | `test-workflow-source-vm-nested-int-array-input-publish` 12/12 PASS | `test_workflow_nested_int_array_input_publish_native.sh` PASS | `workflowNestedIntArrayInputPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B379 PASS | B379 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array input
through the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B379 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## Nested-int-array helper publish batch B380

B380 covers a nested-int-array helper result forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayHelperPublish.vj` | `test-workflow-source-vm-nested-int-array-helper-publish` 12/12 PASS | `test_workflow_nested_int_array_helper_publish_native.sh` PASS | `workflowNestedIntArrayHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B380 PASS | B380 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array helper
result through the `publish` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B380 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Nested-int-array returning Activity publish batch B381

B381 covers a nested-int-array result returned from an Activity and forwarded
to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayReturningActivityPublish.vj` | `test-workflow-source-vm-nested-int-array-returning-activity-publish` 12/12 PASS | `test_workflow_nested_int_array_returning_activity_publish_native.sh` PASS | `workflowNestedIntArrayReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B381 PASS | B381 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array result
returned by the Activity through the `publish` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B381 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nested-int-array artifact literal batch B382

B382 covers a typed nested-int-array literal sent directly to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayArtifactLiteral.vj` | `test-workflow-source-vm-nested-int-array-artifact-literal` 12/12 PASS | `test_workflow_nested_int_array_artifact_literal_native.sh` PASS | `workflowNestedIntArrayArtifactLiteralInvalid.vj` rejected during semantic analysis (`Cannot access member of non-struct type`) | positive + invalid B382 PASS | B382 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array literal
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B382 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Nested-int-array input artifact batch B383

B383 covers a typed nested-int-array workflow input forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayInputArtifact.vj` | `test-workflow-source-vm-nested-int-array-input-artifact` 12/12 PASS | `test_workflow_nested_int_array_input_artifact_native.sh` PASS | `workflowNestedIntArrayInputArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B383 PASS | B383 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array input
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B383 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Nested-int-array helper artifact batch B384

B384 covers a nested-int-array helper result forwarded to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayHelperArtifact.vj` | `test-workflow-source-vm-nested-int-array-helper-artifact` 12/12 PASS | `test_workflow_nested_int_array_helper_artifact_native.sh` PASS | `workflowNestedIntArrayHelperArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B384 PASS | B384 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array helper
result through the `artifact` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B384 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

## Nested-int-array returning Activity artifact batch B385

B385 covers a nested-int-array result returned from an Activity and forwarded
to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-nested-int-array-returning-activity-artifact` 12/12 PASS | `test_workflow_nested_int_array_returning_activity_artifact_native.sh` PASS | `workflowNestedIntArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B385 PASS | B385 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed nested-int-array result
returned by the Activity through the `artifact` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B385 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## String-array input output batch B386

B386 covers a typed string-array workflow input forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayInputOutput.vj` | `test-workflow-source-vm-string-array-input-output` 12/12 PASS | `test_workflow_string_array_input_output_native.sh` PASS | `workflowStringArrayInputOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B386 PASS | B386 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array input through
the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B386 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## String-array helper output batch B387

B387 covers a string-array helper result forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayHelperOutput.vj` | `test-workflow-source-vm-string-array-helper-output` 12/12 PASS | `test_workflow_string_array_helper_output_native.sh` PASS | `workflowStringArrayHelperOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected string, got int`) | positive + invalid B387 PASS | B387 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array helper result
through the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B387 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## String-array publish literal batch B388

B388 covers a typed string-array literal sent directly to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayPublishLiteral.vj` | `test-workflow-source-vm-string-array-publish-literal` 12/12 PASS | `test_workflow_string_array_publish_literal_native.sh` PASS | `workflowStringArrayPublishLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B388 PASS | B388 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array literal through
the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B388 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## String-array input publish batch B389

B389 covers a typed string-array workflow input forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayInputPublish.vj` | `test-workflow-source-vm-string-array-input-publish` 12/12 PASS | `test_workflow_string_array_input_publish_native.sh` PASS | `workflowStringArrayInputPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B389 PASS | B389 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array input through
the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B389 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

## String-array helper publish batch B390

B390 covers a typed string-array helper result forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayHelperPublish.vj` | `test-workflow-source-vm-string-array-helper-publish` 12/12 PASS | `test_workflow_string_array_helper_publish_native.sh` PASS | `workflowStringArrayHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected string, got int`) | positive + invalid B390 PASS | B390 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array helper result
through the `publish` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B390 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

The evidence index and repository whitespace gate also pass after B390:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## String-array artifact literal batch B391

B391 covers a typed string-array literal sent directly to an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayArtifactLiteral.vj` | `test-workflow-source-vm-string-array-artifact-literal` 12/12 PASS | `test_workflow_string_array_artifact_literal_native.sh` PASS | `workflowStringArrayArtifactLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B391 PASS | B391 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array literal
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B391 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B391:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## String-array input artifact batch B392

B392 covers a typed string-array workflow input forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayInputArtifact.vj` | `test-workflow-source-vm-string-array-input-artifact` 12/12 PASS | `test_workflow_string_array_input_artifact_native.sh` PASS | `workflowStringArrayInputArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B392 PASS | B392 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array input through
the `artifact` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B392 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B392:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## String-array helper artifact batch B393

B393 covers a typed string-array helper result forwarded to an `artifact`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayHelperArtifact.vj` | `test-workflow-source-vm-string-array-helper-artifact` 12/12 PASS | `test_workflow_string_array_helper_artifact_native.sh` PASS | `workflowStringArrayHelperArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected string, got int`) | positive + invalid B393 PASS | B393 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array helper result
through the `artifact` boundary and reach the same succeeded terminal state.
The dedicated invalid fixture is rejected during semantic analysis before
Workflow IR/native publication; the formatter accepts both source shapes
according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B393 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

The evidence index and repository whitespace gate also pass after B393:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## String-array returning Activity artifact batch B394

B394 covers a typed string-array result from an external Activity forwarded to
an `artifact` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-string-array-returning-activity-artifact` 12/12 PASS | `test_workflow_string_array_returning_activity_artifact_native.sh` PASS | `workflowStringArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B394 PASS | B394 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array result from
the external Activity through the `artifact` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B394
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B394:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## String-array returning Activity output batch B395

B395 covers a typed string-array result from an external Activity forwarded to
an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayReturningActivityOutput.vj` | `test-workflow-source-vm-string-array-returning-activity-output` 12/12 PASS | `test_workflow_string_array_returning_activity_output_native.sh` PASS | `workflowStringArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B395 PASS | B395 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array result from
the external Activity through the `output` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B395
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B395:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## String-array returning Activity publish batch B396

B396 covers a typed string-array result from an external Activity forwarded to
a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayReturningActivityPublish.vj` | `test-workflow-source-vm-string-array-returning-activity-publish` 12/12 PASS | `test_workflow_string_array_returning_activity_publish_native.sh` PASS | `workflowStringArrayReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B396 PASS | B396 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed string-array result from
the external Activity through the `publish` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B396
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B396:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Nested integer-array helper Activity batch B397

B397 covers a nested integer-array helper result passed through an Activity's
`with` binding:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayHelperWithActivity.vj` | `test-workflow-source-vm-nested-int-array-helper-with-activity` 12/12 PASS | `test_workflow_nested_int_array_helper_with_activity_native.sh` PASS | `workflowNestedIntArrayHelperWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected string, got int`) | positive + invalid B397 PASS | B397 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the nested `[[int]]` helper result
through the Activity `with` boundary and reach the same succeeded terminal
state. The dedicated invalid fixture is rejected during semantic analysis
before Workflow IR/native publication; the formatter accepts both source
shapes according to the semantic-invalid formatting policy, and native `vjls`
preserves the positive/negative diagnostic boundary. B397 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

The evidence index and repository whitespace gate also pass after B397:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Boolean-array output literal batch B398

B398 covers a typed boolean-array literal sent directly to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayOutputLiteral.vj` | `test-workflow-source-vm-bool-array-output-literal` 12/12 PASS | `test_workflow_bool_array_output_literal_native.sh` PASS | `workflowBoolArrayOutputLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B398 PASS | B398 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed boolean-array literal
through the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B398 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B398:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Boolean-array input/output batch B399

B399 covers a typed boolean-array workflow input forwarded to an `output`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayInputOutput.vj` | `test-workflow-source-vm-bool-array-input-output` 12/12 PASS | `test_workflow_bool_array_input_output_native.sh` PASS | `workflowBoolArrayInputOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B399 PASS | B399 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed boolean-array input through
the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B399 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B399:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Boolean-array helper output batch B400

B400 covers a typed boolean-array helper result forwarded to an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayHelperOutput.vj` | `test-workflow-source-vm-bool-array-helper-output` 12/12 PASS | `test_workflow_bool_array_helper_output_native.sh` PASS | `workflowBoolArrayHelperOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected bool, got string`) | positive + invalid B400 PASS | B400 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed boolean-array helper result
through the `output` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B400 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B400:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Boolean-array returning Activity output batch B401

B401 covers a typed boolean-array result from an external Activity forwarded to
an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayReturningActivityOutput.vj` | `test-workflow-source-vm-bool-array-returning-activity-output` 12/12 PASS | `test_workflow_bool_array_returning_activity_output_native.sh` PASS | `workflowBoolArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B401 PASS | B401 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed boolean-array result from
the external Activity through the `output` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B401
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B401:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Boolean-array publish literal batch B402

B402 covers a typed boolean-array literal sent directly to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayPublishLiteral.vj` | `test-workflow-source-vm-bool-array-publish-literal` 12/12 PASS | `test_workflow_bool_array_publish_literal_native.sh` PASS | `workflowBoolArrayPublishLiteralInvalid.vj` rejected during native codegen (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid B402 PASS | B402 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed boolean-array literal
through the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during native lowering before object
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B402 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B402:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Boolean-array input publish batch B403

B403 covers a typed boolean-array workflow input forwarded to a `publish`
sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayInputPublish.vj` | `test-workflow-source-vm-bool-array-input-publish` 12/12 PASS | `test_workflow_bool_array_input_publish_native.sh` PASS | `workflowBoolArrayInputPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B403 PASS | B403 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed boolean-array input through
the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B403 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B403:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Boolean-array helper publish batch B404

B404 covers a typed boolean-array helper result forwarded to a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayHelperPublish.vj` | `test-workflow-source-vm-bool-array-helper-publish` 12/12 PASS | `test_workflow_bool_array_helper_publish_native.sh` PASS | `workflowBoolArrayHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected bool, got string`) | positive + invalid B404 PASS | B404 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed boolean-array helper result
through the `publish` boundary and reach the same succeeded terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B404 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B404:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Boolean-array returning Activity publish batch B405

B405 covers a typed boolean-array result from an external Activity forwarded to
a `publish` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayReturningActivityPublish.vj` | `test-workflow-source-vm-bool-array-returning-activity-publish` 12/12 PASS | `test_workflow_bool_array_returning_activity_publish_native.sh` PASS | `workflowBoolArrayReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B405 PASS | B405 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the typed boolean-array result from
the external Activity through the `publish` boundary and reach the same
succeeded terminal state. The dedicated invalid fixture is rejected during
semantic analysis before Workflow IR/native publication; the formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B405
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B405:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Durable fan-out batch B406

B406 covers durable suspension and restore of a `foreach` fan-out with an
external Activity:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFanoutDurable.vj` | `test-workflow-source-vm-fanout-durable` 12/12 PASS | `test_workflow_fanout_durable_native.sh` PASS | `tests/lsp/corpus/workflowFanoutDurableInvalid.vj` rejected during parse (`Expected function body`) | positive fixture `PASS`; syntax-negative fixture intentionally rejected by formatter with the same parse diagnostics | B406 positive + invalid: 2 cases passed |

The positive source-backed VM and generated macOS native host preserve the
pending wait identity across SQLite save, instance destruction, reload, and
restore, then resume all three fan-out items exactly once in order. The
dedicated invalid LSP fixture uses the unsupported `parallelFor ... limit`
syntax boundary and is rejected during parsing before Workflow IR/native
publication; its formatter rejection is therefore expected syntax handling,
not a formatting mismatch. Native `vjls` preserves the positive/negative
diagnostic boundary. B406 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B406:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable object-member compound assignment batch B407

B407 covers compound assignment to a mutable object member across the full
operator sequence:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableObjectMemberCompoundAssignment.vj` | `test-workflow-source-vm-mutable-object-member-compound` 12/12 PASS | `test_workflow_mutable_object_member_compound_native.sh` PASS | `workflowMutableObjectMemberCompoundAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'counter'`) | positive + invalid B407 PASS | B407 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the mutable object-member binding
through `+=`, `-=`, `*=`, `/=`, and `%=` before reaching the `output` sink and
the same succeeded terminal state. The dedicated invalid fixture is rejected
during semantic analysis before Workflow IR/native publication; the formatter
accepts both source shapes according to the semantic-invalid formatting
policy, and native `vjls` preserves the positive/negative diagnostic boundary.
B407 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B407:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable nested object-member assignment batch B408

B408 covers assignment to a nested object member through a mutable binding:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableNestedObjectMemberAssignment.vj` | `test-workflow-source-vm-mutable-nested-object-member` 12/12 PASS | `test_workflow_mutable_nested_object_member_native.sh` PASS | `workflowMutableNestedObjectMemberAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'envelope'`) | positive + invalid B408 PASS | B408 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the nested `payload.value` mutation
through the mutable object binding and reach the same succeeded `output`
terminal state. The dedicated invalid fixture is rejected during semantic
analysis before Workflow IR/native publication; the formatter accepts both
source shapes according to the semantic-invalid formatting policy, and native
`vjls` preserves the positive/negative diagnostic boundary. B408 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

The evidence index and repository whitespace gate also pass after B408:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable nested aggregate-path assignment batch B409

B409 covers nested aggregate-path assignment through mutable object and array
bindings:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableNestedAggregatePathAssignment.vj` | `test-workflow-source-vm-mutable-nested-aggregate-path` 12/12 PASS | `test_workflow_mutable_nested_aggregate_path_native.sh` PASS | `workflowMutableNestedAggregatePathAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'envelope'`; `Cannot assign to immutable binding 'matrix'`) | positive + invalid B409 PASS | B409 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve assignment through both an indexed
nested object path and an object member inside an array, then reach the same
succeeded `output` terminal state. The dedicated invalid fixture is rejected
during semantic analysis before Workflow IR/native publication; the formatter
accepts both source shapes according to the semantic-invalid formatting
policy, and native `vjls` preserves the positive/negative diagnostic boundary.
B409 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B409:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable nested scalar-path assignment batch B410

B410 covers assignment of scalar and nullable members through an indexed
nested aggregate path:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableNestedScalarPathAssignment.vj` | `test-workflow-source-vm-mutable-nested-scalar-path` 12/12 PASS | `test_workflow_mutable_nested_scalar_path_native.sh` PASS | `workflowMutableNestedScalarPathAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'envelope'`) | positive + invalid B410 PASS | B410 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve updates to integer, float, boolean,
string, and nullable scalar members at `payload[0]`, then reach the same
succeeded `output` terminal state. The dedicated invalid fixture is rejected
during semantic analysis before Workflow IR/native publication; the formatter
accepts both source shapes according to the semantic-invalid formatting
policy, and native `vjls` preserves the positive/negative diagnostic boundary.
B410 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B410:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable nested scalar-path compound assignment batch B411

B411 covers the complete compound-assignment sequence on an indexed nested
scalar member:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableNestedScalarPathCompoundAssignment.vj` | `test-workflow-source-vm-mutable-nested-scalar-path-compound` 12/12 PASS | `test_workflow_mutable_nested_scalar_path_compound_native.sh` PASS | `workflowMutableNestedScalarPathCompoundAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'envelope'`) | positive + invalid B411 PASS | B411 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `+=`, `-=`, `*=`, `/=`, and `%=` on
`payload[0].count`, then reach the same succeeded `output` terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B411 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B411:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable array-index compound assignment batch B412

B412 covers the complete compound-assignment sequence on a mutable array
element:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableArrayIndexCompoundAssignment.vj` | `test-workflow-source-vm-mutable-array-index-compound` 12/12 PASS | `test_workflow_mutable_array_index_compound_native.sh` PASS | `workflowMutableArrayIndexCompoundAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B412 PASS | B412 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve `+=`, `-=`, `*=`, `/=`, and `%=` on
`values[0]`, then reach the same succeeded `output` terminal state. The
dedicated invalid fixture is rejected during semantic analysis before Workflow
IR/native publication; the formatter accepts both source shapes according to
the semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B412 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B412:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable dynamic-array index assignment batch B413

B413 covers a workflow input selecting a mutable array element, followed by
direct and compound assignments:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableDynamicArrayIndexAssignment.vj` | `test-workflow-source-vm-mutable-dynamic-array-index` 12/12 PASS | `test_workflow_mutable_dynamic_array_index_native.sh` PASS | `workflowMutableDynamicArrayIndexAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B413 PASS | B413 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the input-selected array position
through direct assignment and `+=`, `-=`, `*=`, `/=`, and `%=` updates, then
reach the same succeeded `output` terminal state. The dedicated invalid
fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B413 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B413:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable dynamic-object key assignment batch B414

B414 covers a workflow string input selecting a mutable object key, followed
by direct and compound assignments:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableDynamicObjectKeyAssignment.vj` | `test-workflow-source-vm-mutable-dynamic-object-key` 12/12 PASS | `test_workflow_mutable_dynamic_object_key_native.sh` PASS | `workflowMutableDynamicObjectKeyAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B414 PASS | B414 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the input-selected object key through
direct assignment and `+=`, `-=`, `*=`, `/=`, and `%=` updates, then reach the
same succeeded `output` terminal state. The dedicated invalid fixture is
rejected during semantic analysis before Workflow IR/native publication; the
formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B414 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B414:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable nested dynamic-object key assignment batch B415

B415 covers a workflow string input selecting a nested object and mutating its
`count` member through direct and compound assignments:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableNestedDynamicObjectKeyAssignment.vj` | `test-workflow-source-vm-mutable-nested-dynamic-object-key` 12/12 PASS | `test_workflow_mutable_nested_dynamic_object_key_native.sh` PASS | `workflowMutableNestedDynamicObjectKeyAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B415 PASS | B415 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the input-selected nested object
through direct assignment and `+=`, `-=`, `*=`, `/=`, and `%=` updates, then
reach the same succeeded `output` terminal state. The dedicated invalid
fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B415 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B415:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable double dynamic-object key assignment batch B416

B416 covers two workflow string inputs selecting nested object keys, followed
by direct and compound assignment to the nested scalar member:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableDoubleDynamicObjectKeyAssignment.vj` | `test-workflow-source-vm-mutable-double-dynamic-object-key` 12/12 PASS | `test_workflow_mutable_double_dynamic_object_key_native.sh` PASS | `workflowMutableDoubleDynamicObjectKeyAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B416 PASS | B416 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve both input-selected object-key
segments through direct assignment and `+=`, `-=`, `*=`, `/=`, and `%=` updates,
then reach the same succeeded `output` terminal state. The dedicated invalid
fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B416 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B416:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable triple dynamic-object key assignment batch B417

B417 covers three workflow string inputs selecting a three-level nested object
path and assigning its terminal scalar member:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableTripleDynamicObjectKeyAssignment.vj` | `test-workflow-source-vm-mutable-triple-dynamic-object-key` 12/12 PASS | `test_workflow_mutable_triple_dynamic_object_key_native.sh` PASS | `workflowMutableTripleDynamicObjectKeyAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B417 PASS | B417 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve all three input-selected object-key
segments through the terminal `count` assignment and reach the same succeeded
`output` terminal state. The previously missing negative boundary is now
represented by a canonical workflow/LSP fixture pair; it is rejected during
semantic analysis before Workflow IR/native publication. The formatter accepts
both source shapes according to the semantic-invalid formatting policy, and
native `vjls` preserves the positive/negative diagnostic boundary. B417 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B417:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable quadruple dynamic-object key assignment batch B418

B418 covers four workflow string inputs selecting a four-level nested object
path and assigning its terminal scalar member:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableQuadrupleDynamicObjectKeyAssignment.vj` | `test-workflow-source-vm-mutable-quadruple-dynamic-object-key` 12/12 PASS | `test_workflow_mutable_quadruple_dynamic_object_key_native.sh` PASS | `workflowMutableQuadrupleDynamicObjectKeyAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B418 PASS | B418 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve all four input-selected object-key
segments through the terminal `count` assignment and compound updates, then
reach the same succeeded `output` terminal state. The dedicated invalid
fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B418 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B418:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Mutable nested dynamic-array index assignment batch B419

B419 covers a workflow integer input selecting an indexed nested array path,
followed by direct and compound assignment to its terminal scalar member:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMutableNestedDynamicArrayIndexAssignment.vj` | `test-workflow-source-vm-mutable-nested-dynamic-array-index` 12/12 PASS | `test_workflow_mutable_nested_dynamic_array_index_native.sh` PASS | `workflowMutableNestedDynamicArrayIndexAssignmentInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B419 PASS | B419 positive + invalid: 2 cases passed |

The positive VM and native hosts preserve the input-selected array element
through the terminal `count` assignment and `+=`, `-=`, `*=`, `/=`, and `%=`
updates, then reach the same succeeded `output` terminal state. The dedicated
invalid fixture is rejected during semantic analysis before Workflow IR/native
publication; the formatter accepts both source shapes according to the
semantic-invalid formatting policy, and native `vjls` preserves the
positive/negative diagnostic boundary. B419 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B419:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Nested tuple destructuring batch B420

B420 covers nested tuple-pattern destructuring from a two-dimensional integer
array, followed by four explicit output sinks:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedTupleDestructuring.vj` | `test-workflow-source-vm-nested-tuple-destructuring` 12/12 PASS | `test_workflow_nested_tuple_destructuring_native.sh` PASS | `workflowNestedTupleDestructuringInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B420 PASS | B420 positive + invalid: 2 cases passed |

The positive VM and generated-native hosts preserve the nested tuple bindings
`first`, `second`, `third`, and `fourth`, emit values `7`, `8`, `9`, and `10`,
and reach the same succeeded terminal state. The native host additionally
checks the generated operation binding sequence, including all six indexed
array reads and the four output sinks. The dedicated invalid fixture is
rejected during semantic analysis before Workflow IR/native publication; the
formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B420 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B420:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic runtime expression sinks batch B421

B421 covers imported generic helper calls used directly as `output`,
`publish`, and `artifact` sink expressions across integer, float, boolean,
and string instantiations:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericRuntimeExpressionSinks.vj` | `test-workflow-source-vm-imported-generic-runtime-expression-sinks` 12/12 PASS | `test_workflow_imported_generic_runtime_expression_sinks_native.sh` PASS | `workflowImportedGenericRuntimeExpressionSinksInvalid.vj` rejected during semantic analysis (`Cannot assign to immutable binding 'values'`) | positive + invalid B421 PASS | B421 positive + invalid: 2 cases passed |

The positive VM and generated-native hosts preserve imported generic helper
results through two `output` sinks, one `publish`, and one `artifact`, and
reach the same succeeded terminal state. The native host verifies the
evaluate-to-sink operation-result references and the typed integer, float,
boolean, and string payloads at each boundary. The dedicated invalid fixture
is rejected during semantic analysis before Workflow IR/native publication;
the formatter accepts both source shapes according to the semantic-invalid
formatting policy, and native `vjls` preserves the positive/negative
diagnostic boundary. B421 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B421:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Schema-result mixed numeric addition output batch B422

B422 covers a schema-result member read promoted to float before an addition
and emitted through an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedAdditionOutput.vj` | `test-workflow-source-vm-schema-result-mixed-addition-output` 12/12 PASS | `test_workflow_schema_result_with_mixed_addition_output_native.sh` PASS | `workflowSchemaResultWithMixedAdditionOutputInvalid.vj` rejected by the negative native gate with a canonical numeric/type diagnostic | positive + invalid B422 PASS | B422 positive + invalid: 2 cases passed |

The positive VM and generated-native hosts preserve the `Payload.value` member
read, lower the integer-to-float promotion and float addition in the same
order, emit `42.5`, and reach the same succeeded terminal state. The native
host verifies the helper, cast, binary-add, and output operation chain. The
invalid LSP/source-shaped fixture is rejected before native publication with
the expected mixed-type diagnostic; formatter and native `vjls` preserve the
positive/negative boundary. B422 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B422:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Schema-result mixed numeric subtraction output batch B423

B423 covers a schema-result member read promoted to float before a subtraction
and emitted through an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedSubtractionOutput.vj` | `test-workflow-source-vm-schema-result-mixed-subtraction-output` 12/12 PASS | `test_workflow_schema_result_with_mixed_subtraction_output_native.sh` PASS | `workflowSchemaResultWithMixedSubtractionOutputInvalid.vj` rejected by the negative native gate with a canonical numeric/type diagnostic | positive + invalid B423 PASS | B423 positive + invalid: 2 cases passed |

The positive VM and generated-native hosts preserve the `Payload.value` member
read, lower the integer-to-float promotion and float subtraction in the same
order, emit `39.5`, and reach the same succeeded terminal state. The native
host verifies the helper, cast, binary-subtract, and output operation chain.
The invalid LSP/source-shaped fixture is rejected before native publication
with the expected mixed-type diagnostic; formatter and native `vjls` preserve
the positive/negative boundary. B423 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B423:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Schema-result mixed numeric multiplication output batch B424

B424 covers a schema-result member read promoted to float before a
multiplication and emitted through an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedMultiplicationOutput.vj` | `test-workflow-source-vm-schema-result-mixed-multiplication-output` 12/12 PASS | `test_workflow_schema_result_with_mixed_multiplication_output_native.sh` PASS | `workflowSchemaResultWithMixedMultiplicationOutputInvalid.vj` rejected by the negative native gate with a canonical numeric/type diagnostic | positive + invalid B424 PASS | B424 positive + invalid: 2 cases passed |

The positive VM and generated-native hosts preserve the `Payload.value` member
read, lower the integer-to-float promotion and float multiplication in the
same order, emit `61.5`, and reach the same succeeded terminal state. The
native host verifies the helper, cast, binary-multiply, and output operation
chain. The invalid LSP/source-shaped fixture is rejected before native
publication with the expected mixed-type diagnostic; formatter and native
`vjls` preserve the positive/negative boundary. B424 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

The evidence index and repository whitespace gate also pass after B424:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Schema-result mixed numeric division output batch B425

B425 covers a schema-result member read promoted to float before a division
and emitted through an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedDivisionOutput.vj` | `test-workflow-source-vm-schema-result-mixed-division-output` 12/12 PASS | `test_workflow_schema_result_with_mixed_division_output_native.sh` PASS | `workflowSchemaResultWithMixedDivisionOutputInvalid.vj` rejected by the negative native gate with a canonical numeric/type diagnostic | positive + invalid B425 PASS | B425 positive + invalid: 2 cases passed |

The positive VM and generated-native hosts preserve the `Payload.value` member
read, lower the integer-to-float promotion and float division in the same
order, emit `20.5`, and reach the same succeeded terminal state. The native
host verifies the helper, cast, binary-divide, and output operation chain. The
invalid LSP/source-shaped fixture is rejected before native publication with
the expected mixed-type diagnostic; formatter and native `vjls` preserve the
positive/negative boundary. B425 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B425:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Schema-result mixed numeric modulo output batch B426

B426 covers a schema-result member read promoted to float before a modulo
operation and emitted through an `output` sink:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedModuloOutput.vj` | `test-workflow-source-vm-schema-result-mixed-modulo-output` 12/12 PASS | `test_workflow_schema_result_with_mixed_modulo_output_native.sh` PASS | `workflowSchemaResultWithMixedModuloOutputInvalid.vj` rejected by the negative native gate with a canonical numeric/type diagnostic | positive + invalid B426 PASS | B426 positive + invalid: 2 cases passed |

The positive VM and generated-native hosts preserve the `Payload.value` member
read, lower the integer-to-float promotion and float modulo in the same order,
emit `1.0`, and reach the same succeeded terminal state. The native host
verifies the helper, cast, binary-modulo, and output operation chain. The
invalid LSP/source-shaped fixture is rejected before native publication with
the expected mixed-type diagnostic; formatter and native `vjls` preserve the
positive/negative boundary. B426 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B426:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Durable compensation snapshot batch B427

B427 covers suspension-time compensation snapshot persistence and recovery for
a durable workflow containing external preparation, compensation, approval
wait, and a failing activity:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowCompensationDurable.vj` | `test-workflow-source-vm-compensation-snapshot` 12/12 PASS | `test_workflow_compensation_snapshot_native.sh` PASS | `workflowCompensationExecutionInvalid.vj` rejected during workflow code generation (`Workflow entry 'release' cannot be lowered`) | positive + invalid B427 PASS | B427 positive + invalid: 2 cases passed |

The VM and generated-native hosts both suspend at the approval wait, snapshot
the registered compensation, persist and reload that snapshot through the
state store, restore the instance, and resume into the same failed terminal
state with the call order `explode`, then `undo`. The native host uses the
same ABI-level persistence/recovery path rather than a helper-only assertion.
The existing invalid compensation fixture remains rejected at the workflow
lowering boundary; formatter and native `vjls` preserve the positive/negative
diagnostic boundary. B427 closes `1/1` newly selected host-backed owner; the
M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B427:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Try/catch/finally execution batch B428

B428 covers native-language `try` execution with catch/finally recovery,
suspension/resume, and the corresponding invalid no-handler boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowTryCatchFinallyExecution.vj`, `workflowTrySuspension.vj` | `test-workflow-source-vm-try` 12/12 PASS | `test_workflow_try_execution_native.sh` PASS; `test_workflow_try_source_native.sh` PASS | `workflowTryWithoutHandlerInvalid.vj` rejected during parsing (`try statement must have at least one catch clause or a finally block`) | valid source shapes PASS; invalid shape intentionally rejected with the same parser diagnostic | B428 positive + invalid: 3 cases passed |

The VM and generated-native hosts preserve the activity failure path through
typed/generic catch handling and finally cleanup. The suspension variant also
preserves wait registration, resume, try snapshot persistence/reload, and
recovery call order. The native hosts exercise the same ABI runtime path rather
than only checking parser output. The invalid no-handler fixture is rejected
at the parser boundary; formatter and native `vjls` preserve the same
positive/negative diagnostic boundary. B428 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B428:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Cancellation current-scope batch B429

B429 covers source-level `cancel currentScope` and its invalid target
boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowCancelCurrentScope.vj` | `test-workflow-source-vm-cancel` 12/12 PASS | `test_workflow_cancel_source_native.sh` PASS | `workflowCancelCurrentScopeInvalid.vj` rejected during semantic analysis (`Undefined variable 'cancel'`) | positive + invalid B429 PASS | B429 positive + invalid: 2 cases passed |

The VM and generated-native hosts agree on current-scope cancellation and the
resulting host callback behavior. The invalid spelling is rejected before
Workflow IR/native publication. B429 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

## Cancellation parent-scope batch B430

B430 covers source-level `cancel parentScope` inside a parallel branch and its
invalid lowering boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowCancelParentScope.vj` | `test-workflow-source-vm-cancel-parent` 12/12 PASS | `test_workflow_cancel_parent_source_native.sh` PASS | `workflowCancelParentScopeInvalid.vj` rejected during workflow lowering (`Workflow entry 'release' cannot be lowered`) | positive + invalid B430 PASS | B430 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve parent-scope cancellation from the
parallel branch and agree on the subsequent terminal behavior. The invalid
fixture is rejected at the owning Workflow lowering boundary. B430 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Cancellation Activity-expression batch B431

B431 covers source-level cancellation of a declared Activity reference and
its invalid target boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowCancelExpression.vj` | `test-workflow-source-vm-cancel-expression` 12/12 PASS | `test_workflow_cancel_expression_source_native.sh` PASS | `workflowCancelExpressionInvalid.vj` rejected during semantic analysis (`workflow cancel targets must be currentScope, parentScope, or a declared Activity reference`) | positive + invalid B431 PASS | B431 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the declared Activity cancellation
target and agree on the callback sequence. The invalid target is rejected
before Workflow IR/native publication. B431 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B429–B431:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Suspended try/catch/finally batch B432

B432 records the dedicated suspended-try VM owner, complementing the main
try/catch/finally execution owner:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowTrySuspension.vj` | `test-workflow-source-vm-try-suspension` 12/12 PASS | `test_workflow_try_source_native.sh` PASS | `workflowTryWithoutHandlerInvalid.vj` rejected during parsing (`try statement must have at least one catch clause or a finally block`) | positive B432 PASS; invalid shape intentionally rejected with the same parser diagnostic | B432 positive + invalid: 2 cases passed |

The dedicated VM and generated-native hosts preserve wait registration,
suspension/resume, catch recovery, finally cleanup, and the try snapshot
boundary at the same terminal state. The invalid no-handler fixture remains
rejected at the parser boundary. B432 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B432:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Nullable generic Activity argument batch B433

B433 covers a nullable generic value transported through a typed Activity
argument and its incompatible-field diagnostic boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableGenericActivityArgument.vj` | `test-workflow-source-vm-nullable-generic-activity` 12/12 PASS | `test_workflow_nullable_generic_activity_native.sh` PASS | `workflowNullableGenericActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B433 PASS | B433 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the nullable generic Activity
argument type and payload through the same host boundary and reach the same
succeeded terminal state. The invalid fixture is rejected before Workflow IR
and native publication with the owning field-type diagnostic. B433 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B433:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Static aggregate Activity argument batch B434

B434 covers a static aggregate literal transported through an `any`-typed
external Activity argument:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStaticAggregateWithActivityArgument.vj` | `test-workflow-source-vm-static-aggregate-activity-argument` 12/12 PASS | `test_workflow_static_aggregate_activity_argument_native.sh` PASS | `workflowStaticAggregateWithActivityArgumentInvalid.vj` rejected during workflow lowering (`Workflow entry 'release' cannot be lowered`) | positive + invalid B434 PASS | B434 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the aggregate JSON payload
`{"value":42,"tags":[true,null]}` and the declared `any` Activity parameter
contract through the same host boundary. The invalid fixture is rejected at
the owning Workflow lowering boundary before native publication. B434 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B434:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic input data-sink batch B435

B435 covers an imported generic schema input projected into an explicit data
sink and its missing-member diagnostic boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericInputDataSinkBinding.vj` | `test-workflow-source-vm-imported-generic-input-data-sink` 12/12 PASS | `test_workflow_imported_generic_input_data_sink_native.sh` PASS | `workflowImportedGenericInputDataSinkBindingInvalid.vj` rejected during semantic analysis (`Struct 'ImportedEnvelope' has no member or method 'missing'`) | positive + invalid B435 PASS | B435 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported generic schema input,
its projection, and the resulting data-sink payload through the same host
boundary. The invalid fixture is rejected before Workflow IR/native
publication with the owning schema-member diagnostic. B435 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

The evidence index and repository whitespace gate also pass after B435:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported nullable generic input data-sink batch B436

B436 covers an imported nullable generic schema input projected into an
explicit data sink and its missing-member diagnostic boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableGenericInputDataSinkBinding.vj` | `test-workflow-source-vm-imported-nullable-generic-input-data-sink` 12/12 PASS | `test_workflow_imported_nullable_generic_input_data_sink_native.sh` PASS | `workflowImportedNullableGenericInputDataSinkBindingInvalid.vj` rejected during semantic analysis (`Struct 'ImportedEnvelope' has no member or method 'missing'`) | positive + invalid B436 PASS | B436 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported nullable generic schema
input, its projection, and the resulting data-sink payload through the same
host boundary. The invalid fixture is rejected before Workflow IR/native
publication with the owning schema-member diagnostic. B436 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

The evidence index and repository whitespace gate also pass after B436:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported nullable generic input-member data-sink batch B437

B437 covers nullable generic input-member projections transported into data
sinks and their repeated missing-member diagnostic boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableGenericInputMemberDataSinkBinding.vj` | `test-workflow-source-vm-imported-nullable-generic-input-member-data-sink` 12/12 PASS | `test_workflow_imported_nullable_generic_input_member_data_sink_native.sh` PASS | `workflowImportedNullableGenericInputMemberDataSinkBindingInvalid.vj` rejected during semantic analysis (`Struct 'Order' has no member or method 'missing'`) | positive + invalid B437 PASS | B437 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the nullable generic input-member
projections and their data-sink payloads through the same imported schema and
host boundary. The invalid fixture is rejected before Workflow IR/native
publication with the owning schema-member diagnostic at each invalid use.
B437 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B437:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic input-member data-sink batch B438

B438 covers imported generic input-member projections transported into data
sinks and their missing-member diagnostic boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericInputMemberDataSinkBinding.vj` | `test-workflow-source-vm-imported-generic-input-member-data-sink` 12/12 PASS | `test_workflow_imported_generic_input_member_data_sink_native.sh` PASS | `workflowImportedGenericInputMemberDataSinkBindingInvalid.vj` rejected during semantic analysis (`Struct 'Order' has no member or method 'missing'`) | positive + invalid B438 PASS | B438 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported generic input-member
projections and their data-sink payloads through the same schema and host
boundary. The invalid fixture is rejected before Workflow IR/native
publication with the owning schema-member diagnostic. B438 closes `1/1`
newly selected host-backed owner; the M14 denominator remains the unchanged
`695` source owner groups.

The evidence index and repository whitespace gate also pass after B438:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic input index-suffix data-sink batch B439

B439 covers imported generic input projections with a dynamic array index and
static suffix transported into data sinks:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericInputIndexSuffixDataSinkBinding.vj` | `test-workflow-source-vm-imported-generic-input-index-suffix-data-sink` 12/12 PASS | `test_workflow_imported_generic_input_index_suffix_data_sink_native.sh` PASS | `workflowImportedGenericInputIndexSuffixDataSinkBindingInvalid.vj` rejected during semantic analysis (`Array index must be integer`) | positive + invalid B439 PASS | B439 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported generic input root,
dynamic index, static suffix, and resulting data-sink payload through the same
schema path. The invalid fixture is rejected before Workflow IR/native
publication with the owning index-type diagnostic. B439 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

The evidence index and repository whitespace gate also pass after B439:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Typed array Activity argument batch B440

B440 covers a declared `[int]` Activity argument receiving a typed array
literal and its element-type diagnostic boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowTypedArrayActivityArgument.vj` | `test-workflow-source-vm-typed-array-activity` 12/12 PASS | `test_workflow_typed_array_activity_native.sh` PASS | `workflowTypedArrayActivityArgumentInvalid.vj` rejected by the typed-array negative gate (`[int]` argument contains a boolean element) | positive + invalid B440 PASS | B440 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the declared `[int]` Activity
parameter and the array payload `[41, 42, 43]` through the same host boundary.
The invalid fixture is rejected before Workflow IR/native publication by the
element-type validator. B440 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B440:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Builtin array Activity matrix batch B441

B441 covers the builtin typed-array matrix across scalar element types and
nested arrays:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBuiltinArrayActivityArgumentMatrix.vj` | `test-workflow-source-vm-builtin-array-activity-matrix` 12/12 PASS | `test_workflow_builtin_array_activity_matrix_native.sh` PASS | `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` rejected by the typed-array matrix negative gate | positive + invalid B441 PASS | B441 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve `[float]`, `[bool]`, `[string]`,
`[object]`, `[[int]]`, and `[[float]]` Activity argument payloads across the
same host boundary. The invalid fixture rejects both a scalar element mismatch
and a nested matrix element mismatch before native publication. B441 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B441:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Named schema literal Activity argument batch B442

B442 covers a named schema literal passed to an external Activity and its
schema-validation negative boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNamedSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-named-schema-literal-activity` 12/12 PASS | `test_workflow_named_schema_literal_activity_native.sh` PASS | `workflowNamedSchemaLiteralActivityArgumentInvalid.vj` rejected by the named-schema literal negative gate | positive + invalid B442 PASS | B442 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the named schema literal shape and
field payload through the declared Activity parameter contract. The invalid
fixture is rejected by the owning schema validator before native publication.
B442 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B442:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported schema literal Activity argument batch B443

B443 covers an imported named-schema literal passed to an external Activity
and its field-type validation boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-imported-schema-literal-activity` 12/12 PASS | `test_workflow_imported_schema_literal_activity_native.sh` PASS | `workflowImportedSchemaLiteralActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected string, got int`) | positive + invalid B443 PASS | B443 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported schema identity, field
shape, and literal payload through the declared Activity parameter contract.
The invalid fixture is rejected before Workflow IR/native publication with the
owning field-type diagnostic. B443 closes `1/1` newly selected host-backed
owner; the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B443:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Generic schema literal Activity argument batch B444

B444 covers a generic schema literal passed to an external Activity and its
field-type validation boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-generic-schema-literal-activity` 12/12 PASS | `test_workflow_generic_schema_literal_activity_native.sh` PASS | `workflowGenericSchemaLiteralActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`) | positive + invalid B444 PASS | B444 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the generic schema instantiation,
literal field shape, and Activity argument payload through the same declared
contract. The invalid fixture is rejected before Workflow IR/native
publication with the owning field-type diagnostic. B444 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

The evidence index and repository whitespace gate also pass after B444:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic-alias default schema literal Activity batch B445

B445 revalidates the imported generic-alias default-schema literal Activity
path and its field-type validation boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericAliasDefaultSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-imported-generic-alias-default-activity` 12/12 PASS | `test_workflow_imported_generic_alias_default_activity_native.sh` PASS | `workflowImportedGenericAliasDefaultSchemaLiteralActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`) | positive + invalid B445 PASS | B445 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported generic alias, its
default schema instantiation, literal field shape, and Activity argument
payload through the same contract. The invalid fixture is rejected before
Workflow IR/native publication with the owning field-type diagnostic. B445
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B445:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Generic-alias schema literal Activity batch B446

B446 revalidates the generic-alias schema literal Activity path and its
field-type validation boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericAliasSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-generic-alias-schema-literal-activity` 12/12 PASS | `test_workflow_generic_alias_schema_literal_activity_native.sh` PASS | `workflowGenericAliasSchemaLiteralActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`) | positive + invalid B446 PASS | B446 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the generic alias instantiation,
schema literal field shape, and Activity argument payload through the same
declared contract. The invalid fixture is rejected before Workflow IR/native
publication with the owning field-type diagnostic. B446 closes `1/1` newly
selected host-backed owner; the M14 denominator remains the unchanged `695`
source owner groups.

The evidence index and repository whitespace gate also pass after B446:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic-alias schema literal Activity batch B447

B447 revalidates the imported generic-alias schema literal Activity path and
its field-type validation boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericAliasSchemaLiteralActivityArgument.vj` | `test-workflow-source-vm-imported-generic-alias-schema-literal-activity` 12/12 PASS | `test_workflow_imported_generic_alias_schema_literal_activity_native.sh` PASS | `workflowImportedGenericAliasSchemaLiteralActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`) | positive + invalid B447 PASS | B447 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported generic alias
instantiation, schema literal field shape, and Activity argument payload
through the same contract. The invalid fixture is rejected before Workflow IR
and native publication with the owning field-type diagnostic. B447 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B447:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Generic-alias schema input with Activity batch B448

B448 revalidates a generic-alias schema input transported through an Activity
`with` argument and its applied-schema identity boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericAliasSchemaInputWithActivity.vj` | `test-workflow-source-vm-generic-alias-schema-input-with-activity` 12/12 PASS | `test_workflow_generic_alias_schema_input_with_activity_native.sh` PASS | `workflowGenericAliasSchemaInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected Envelope<Order>, got Envelope<Wrong>`) | positive + invalid B448 PASS | B448 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the generic alias application,
schema identity, and Activity `with` payload through the same declared
contract. The invalid fixture is rejected before Workflow IR/native
publication with the owning applied-schema compatibility diagnostic. B448
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B448:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic-alias input/output batch B449

B449 revalidates imported generic-alias schema input transported through an
`input`/`output` workflow boundary and its missing-member diagnostic:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericAliasInputOutput.vj` | `test-workflow-source-vm-imported-generic-alias-input-output` 12/12 PASS | `test_workflow_imported_generic_alias_input_output_native.sh` PASS | `workflowImportedGenericAliasInputOutputInvalid.vj` rejected during semantic analysis (`Struct 'ImportedEnvelope' has no member or method 'missing'`) | positive + invalid B449 PASS | B449 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported generic-alias schema
through the input binding, output projection, and host-visible terminal
payload. The invalid fixture is rejected before Workflow IR/native publication
with the owning schema-member diagnostic. B449 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B449:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic-alias input/publish batch B450

B450 revalidates imported generic-alias schema input transported through an
`input`/`publish` workflow boundary and its missing-member diagnostic:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericAliasInputPublish.vj` | `test-workflow-source-vm-imported-generic-alias-input-publish` 12/12 PASS | `test_workflow_imported_generic_alias_input_publish_native.sh` PASS | `workflowImportedGenericAliasInputPublishInvalid.vj` rejected during semantic analysis (`Struct 'ImportedEnvelope' has no member or method 'missing'`) | positive + invalid B450 PASS | B450 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported generic-alias schema
through the input binding, publish projection, and host-visible terminal
payload. The invalid fixture is rejected before Workflow IR/native publication
with the owning schema-member diagnostic. B450 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B450:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Imported generic-alias input/artifact batch B451

B451 revalidates imported generic-alias schema input transported through an
`input`/`artifact` workflow boundary and its missing-member diagnostic:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericAliasInputArtifact.vj` | `test-workflow-source-vm-imported-generic-alias-input-artifact` 12/12 PASS | `test_workflow_imported_generic_alias_input_artifact_native.sh` PASS | `workflowImportedGenericAliasInputArtifactInvalid.vj` rejected during semantic analysis (`Struct 'ImportedEnvelope' has no member or method 'missing'`) | positive + invalid B451 PASS | B451 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the imported generic-alias schema
through the input binding, artifact projection, and host-visible terminal
payload. The invalid fixture is rejected before Workflow IR/native publication
with the owning schema-member diagnostic. B451 closes `1/1` newly selected
host-backed owner; the M14 denominator remains the unchanged `695` source
owner groups.

The evidence index and repository whitespace gate also pass after B451:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Dynamic object index-key batch B452

B452 revalidates dynamic object indexing with string-key and integer-index
paths and its invalid dynamic-index diagnostic boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectIndexKey.vj` | `test-workflow-source-vm-dynamic-object-index-key` 12/12 PASS | `test_workflow_dynamic_object_index_key_native.sh` PASS | `workflowDynamicObjectIndexKeyInvalid.vj` rejected during semantic analysis (`Dynamic index must be a string key or integer index`) | positive + invalid B452 PASS | B452 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve dynamic object key/index selection
and the resulting member payload through the same workflow path. The invalid
fixture is rejected before Workflow IR/native publication with the owning
dynamic-index diagnostic. B452 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B452:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Dynamic object index sinks batch B453

B453 revalidates dynamic object index projections across the explicit output,
publish, and artifact sinks and their invalid-index diagnostic boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectIndexSinks.vj` | `test-workflow-source-vm-dynamic-object-index-sinks` 12/12 PASS | `test_workflow_dynamic_object_index_sinks_native.sh` PASS | `workflowDynamicObjectIndexSinksInvalid.vj` rejected during semantic analysis (`Dynamic index must be a string key or integer index`) | positive + invalid B453 PASS | B453 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve dynamic object index projections at
all three explicit sink boundaries. The invalid fixture is rejected before
Workflow IR/native publication with the owning dynamic-index diagnostic. B453
closes `1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B453:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Dynamic object key-index sinks batch B454

B454 revalidates dynamic object key-plus-index projections across the explicit
output, publish, and artifact sinks and their invalid-index diagnostic:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectKeyIndexSinks.vj` | `test-workflow-source-vm-dynamic-object-key-index-sinks` 12/12 PASS | `test_workflow_dynamic_object_key_index_sinks_native.sh` PASS | `workflowDynamicObjectKeyIndexSinksInvalid.vj` rejected during semantic analysis (`Dynamic index must be a string key or integer index`) | positive + invalid B454 PASS | B454 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the combined dynamic object-key and
array-index projections at all three explicit sink boundaries. The invalid
fixture is rejected before Workflow IR/native publication with the owning
dynamic-index diagnostic. B454 closes `1/1` newly selected host-backed owner;
the M14 denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B454:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Dynamic object key suffix batch B455

B455 revalidates dynamic object-key projection followed by a static member
suffix and its invalid lowering boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectKeySuffix.vj` | `test-workflow-source-vm-dynamic-object-key-suffix` 12/12 PASS | `test_workflow_dynamic_object_key_suffix_native.sh` PASS | `workflowDynamicObjectKeySuffixInvalid.vj` rejected during workflow code generation (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B455 PASS | B455 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve the dynamic key selection and
static suffix projection through the same workflow path. The invalid fixture
is rejected at the owning Workflow lowering boundary before native publication.
B455 closes `1/1` newly selected host-backed owner; the M14 denominator remains
the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B455:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Nullable object-key sinks batch B456

B456 revalidates nullable object-root dynamic key projections across the
Activity, output, publish, and artifact sinks and their invalid-index boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableObjectKeySinks.vj` | `test-workflow-source-vm-nullable-object-key-sinks` 12/12 PASS | `test_workflow_nullable_object_key_sinks_native.sh` PASS | `workflowNullableObjectKeySinksInvalid.vj` rejected during semantic analysis (`Dynamic index must be a string key or integer index`) | positive + invalid B456 PASS | B456 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve nullable object-root behavior for
both populated and null roots, and agree at the Activity, output, publish,
and artifact boundaries. The invalid fixture is rejected before Workflow
IR/native publication with the owning dynamic-index diagnostic. B456 closes
`1/1` newly selected host-backed owner; the M14 denominator remains the
unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B456:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Dynamic object key batch B457

B457 revalidates dynamic object-key projection and its invalid lowering
boundary:

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicObjectKey.vj` | `test-workflow-source-vm-dynamic-object-key` 12/12 PASS | `test_workflow_dynamic_object_key_native.sh` PASS | `workflowDynamicObjectKeyInvalid.vj` rejected during workflow code generation (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B457 PASS | B457 positive + invalid: 2 cases passed |

The VM and generated-native hosts preserve dynamic object-key selection and
the resulting member payload through the same workflow path. The invalid
fixture is rejected at the owning Workflow lowering boundary before native
publication. B457 closes `1/1` newly selected host-backed owner; the M14
denominator remains the unchanged `695` source owner groups.

The evidence index and repository whitespace gate also pass after B457:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

## Object fan-out batch B458

The bounded object-input fan-out owner now has an executable positive and
negative pair. `workflowFanoutObjectInput.vj` covers both `foreach` and
`parallelFor` over host-resolved object records, while the independent native
host receives the same three JSON records through both fan-out controls. The
negative fixture keeps the same control surface but calls the declared
Activity without its required argument, so the owning semantic phase rejects
it before IR/native publication rather than relying on a parser-invalid
fixture.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFanoutObjectInput.vj` | `test-workflow-source-vm-object-fanout` 12/12 PASS | `test_workflow_object_fanout_native.sh` PASS | `workflowFanoutObjectInputInvalid.vj` rejected during semantic analysis (`Expected at least 1 arguments, got 0`) | positive + invalid B458 PASS | B458 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B458 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Reduce-result dynamic projection batch B459

The reduce-result dynamic projection owner now has independent source-backed
VM and generated-native execution. Two mapped aggregate families (`Envelope`
and recursive `Tree`) are reduced and then projected through dynamic result
paths into `output`, `publish`, and `artifact`; both implementations preserve
the same terminal values and sink counts. The negative owner rejects an
undefined dynamic selector during semantic analysis before IR/native
publication.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowReduceResultDynamicProjection.vj` | `test-workflow-source-vm-reduce-dynamic-projection` 12/12 PASS | `test_workflow_reduce_dynamic_projection_native.sh` PASS | `workflowReduceResultDynamicProjectionInvalid.vj` rejected during semantic analysis (`Undefined variable 'missingPosition'`; `Expression is not indexable`) | positive + invalid B459 PASS | B459 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B459 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Status boundary

## Map-result dynamic projection batch B460

The map-result dynamic projection owner now has independent source-backed VM
and generated-native execution. Mapped `Envelope<Order>` and recursive
`Tree<int>` results are projected through dynamic aggregate paths into all
three sinks, with identical terminal values and sink counts on both paths.
The negative owner rejects an undefined dynamic selector during semantic
analysis before IR/native publication.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultDynamicProjection.vj` | `test-workflow-source-vm-map-dynamic-projection` 12/12 PASS | `test_workflow_map_dynamic_projection_native.sh` PASS | `workflowMapAggregateResultDynamicProjectionInvalid.vj` rejected during semantic analysis (`Undefined variable 'missingPosition'`; `Array index must be integer`) | positive + invalid B460 PASS | B460 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B460 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Status boundary

## Map mixed-dynamic projection batch B461

The mixed dynamic projection owner now has independent source-backed VM and
generated-native execution. It combines a dynamic outer map index with a
second dynamic history/child selector for both `Envelope<Order>` and
recursive `Tree<int>` results, and preserves identical terminal values across
`output`, `publish`, and `artifact`. The negative owner rejects a string
selector at semantic analysis before IR/native publication.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultMixedDynamicProjection.vj` | `test-workflow-source-vm-map-mixed-dynamic-projection` 12/12 PASS | `test_workflow_map_mixed_dynamic_projection_native.sh` PASS | `workflowMapAggregateResultMixedDynamicProjectionInvalid.vj` rejected during semantic analysis (`Array index must be integer`) | positive + invalid B461 PASS | B461 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B461 closes `1/1` newly selected host-backed owner; the M14 denominator
remains the unchanged `695` source owner groups.

## Status boundary

## Primitive scalar map/reduce batch B462

The primitive scalar map/reduce owner now has a source-side negative fixture
as well as its existing positive and LSP fixtures. The focused source-backed
VM fan-out host passed `12/12`; the native source gate passed scalar
map/reduce emission, the native adapter passed, and the durable native fanout
revalidation remained green. The invalid reducer binding is rejected during
semantic analysis before IR/native publication.

| Fixture/owner | VM/source-native evidence | Native ABI/adapter | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceScalars.vj` | `test-workflow-source-vm-fanout-durable` 12/12 PASS; `test_workflow_source_native.sh` scalar emission PASS | `test-workflow-native-adapter` PASS; `test_workflow_fanout_durable_native.sh` PASS | `workflowMapReduceScalarsInvalid.vj` rejected during semantic analysis (`Workflow reduce requires a declared two-input reducer Activity`) | positive + invalid B462 PASS | B462 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B462 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Named-schema member-input batch B463

The named-schema member-input owner now has a complete source/native
positive-negative pair. A `Customer` JSON input is materialized through the
`id` member path and reaches the typed integer Activity identically on the
source-backed VM and generated-native host. The negative owner passes parsing
but rejects the incompatible `Address` member during semantic analysis before
IR/native publication.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMemberInput.vj` | `test-workflow-source-vm-host` 12/12 PASS | `test_workflow_member_input_native.sh` PASS | `workflowMemberInputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got Address`) | positive + invalid B463 PASS | B463 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B463 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Nullable generic Activity batch B464

The nullable generic Activity owner has complete source-backed VM and
generated-native parity. A nullable `Envelope<int>` argument is materialized
and delivered to the Activity on both paths; the incompatible string member
negative is rejected during semantic analysis before IR/native publication.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableGenericActivityArgument.vj` | `test-workflow-source-vm-nullable-generic-activity` 12/12 PASS | `test_workflow_nullable_generic_activity_native.sh` PASS | `workflowNullableGenericActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B464 PASS | B464 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B464 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Scalar output literal batch B465

The scalar output-literal owner now has a complete source positive-negative
pair. The literal integer `7` reaches the independent native output host, and
the incompatible evaluator call is rejected by the owning Workflow semantic
boundary before IR/native publication. Source lowering, formatter, and native
LSP positive/negative cases remain green.

| Fixture/owner | Source lowering | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowOutputLiteral.vj` | `test-workflow-source-lowering` 12/12 PASS | `test_workflow_output_literal_native.sh` PASS | `workflowOutputInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + invalid B465 PASS | B465 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B465 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Scalar output input-binding batch B466

The scalar output-binding owner now has a complete shared positive-negative
pair. Host input `orderId=41` reaches the output sink identically through the
VM CLI and the independent generated-native source-host harness. The shared
input-scope negative is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM/source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowOutputBinding.vj` | `vj run --input orderId=41` PASS; `test-workflow-source-vm-host` 12/12 PASS | `test_workflow_source_native_host.sh` PASS | `workflowInputInvalid.vj` rejected during semantic analysis (`Workflow input declarations are allowed only in the workflow entry body`) | positive + invalid B466 PASS | B466 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B466 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Integer publish literal batch B467

The integer publish-literal owner has a complete positive and negative pair.
Literal `7` reaches the publish callback on the source-backed VM and the
independent generated-native host. The incompatible object-member projection
is rejected at the owning Workflow lowering boundary before native emission;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerPublishLiteral.vj` | `test-workflow-source-vm-integer-publish-literal` 12/12 PASS | `test_workflow_integer_publish_literal_native.sh` PASS | `workflowIntegerPublishLiteralInvalid.vj` rejected during Workflow code generation (`Workflow entry 'release' cannot be lowered`, error 5) | positive + invalid B467 PASS | B467 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B467 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Integer publish input-binding batch B468

The integer publish input-binding owner has a complete positive and negative
pair. Host input `orderId=41` reaches the publish callback unchanged on the
source-backed VM and independent generated-native host. An undefined input is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerPublishBinding.vj` | `test-workflow-source-vm-integer-publish-binding` 12/12 PASS | `test_workflow_integer_publish_binding_native.sh` PASS | `workflowIntegerPublishBindingInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B468 PASS | B468 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B468 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Integer helper publish batch B469

The integer helper-publish owner has a complete positive and negative pair.
The pure helper result `41` reaches the publish callback as an operation
result on both source-backed VM and generated-native paths. An incompatible
string helper argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerHelperPublish.vj` | `test-workflow-source-vm-integer-helper-publish` 12/12 PASS | `test_workflow_integer_helper_publish_native.sh` PASS | `workflowIntegerHelperPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B469 PASS | B469 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B469 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Integer returning-Activity publish batch B470

The integer returning-Activity publish owner has a complete positive and
negative pair. Returning Activity value `42` reaches the publish callback as
an operation result on source-backed VM and generated-native paths. An
incompatible string Activity argument is rejected during semantic analysis
before IR/native publication; formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerReturningActivityPublish.vj` | `test-workflow-source-vm-integer-returning-activity-publish` 12/12 PASS | `test_workflow_integer_returning_activity_publish_native.sh` PASS | `workflowIntegerReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B470 PASS | B470 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B470 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Integer returning-Activity `with` batch B471

The integer returning-Activity `with` owner has a complete positive and
negative pair. Returning value `42` is materialized into the consuming Activity
on source-backed VM and generated-native paths. An incompatible string result
is rejected during semantic analysis before IR/native publication; formatter
and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerReturningActivityWith.vj` | `test-workflow-source-vm-integer-returning-activity-with` 12/12 PASS | `test_workflow_integer_returning_activity_with_native.sh` PASS | `workflowIntegerReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B471 PASS | B471 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B471 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Float returning-Activity `with` batch B472

The float returning-Activity `with` owner has a complete positive and negative
pair. Returning float `4.0` is materialized into the consuming Activity on
source-backed VM and generated-native paths. An incompatible string result is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatReturningActivityWith.vj` | `test-workflow-source-vm-float-returning-activity-with` 12/12 PASS | `test_workflow_float_returning_activity_with_native.sh` PASS | `workflowFloatReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`) | positive + invalid B472 PASS | B472 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B472 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## Boolean returning-Activity `with` batch B473

The boolean returning-Activity `with` owner has a complete positive and
negative pair. Returning value `true` is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
string result is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanReturningActivityWith.vj` | `test-workflow-source-vm-boolean-returning-activity-with` 12/12 PASS | `test_workflow_boolean_returning_activity_with_native.sh` PASS | `workflowBooleanReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected bool, got string`) | positive + invalid B473 PASS | B473 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B473 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Status boundary

## String returning-Activity `with` batch B474

The string returning-Activity `with` owner has a complete positive and
negative pair. Returning string `ready` is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
integer result is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringReturningActivityWith.vj` | `test-workflow-source-vm-string-returning-activity-with` 12/12 PASS | `test_workflow_string_returning_activity_with_native.sh` PASS | `workflowStringReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected string, got int`) | positive + invalid B474 PASS | B474 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B474 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Null returning-Activity `with` batch B475

The null returning-Activity `with` owner has a complete positive and negative
pair. Returning `null` is materialized into the consuming Activity on
source-backed VM and generated-native paths. An incompatible string result is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullReturningActivityWith.vj` | `test-workflow-source-vm-null-returning-activity-with` 12/12 PASS | `test_workflow_null_returning_activity_with_native.sh` PASS | `workflowNullReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected null, got string`) | positive + invalid B475 PASS | B475 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B475 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-scalar returning-Activity `with` batch B476

The nullable-scalar returning-Activity `with` owner has a complete positive
and negative pair. Returning nullable `int?` with `null` is materialized into
the consuming Activity on source-backed VM and generated-native paths. An
incompatible string result is rejected during semantic analysis before
IR/native publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableScalarReturningActivityWith.vj` | `test-workflow-source-vm-nullable-scalar-returning-activity-with` 12/12 PASS | `test_workflow_nullable_scalar_returning_activity_with_native.sh` PASS | `workflowNullableScalarReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int?, got string`) | positive + invalid B476 PASS | B476 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B476 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-object returning-Activity `with` batch B477

The nullable-object returning-Activity `with` owner has a complete positive
and negative pair. Returning nullable object data is materialized into the
consuming Activity on source-backed VM and generated-native paths. An
incompatible string argument is rejected during semantic analysis before
IR/native publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableObjectReturningActivityWith.vj` | `test-workflow-source-vm-nullable-object-returning-activity-with` 12/12 PASS | `test_workflow_nullable_object_returning_activity_with_native.sh` PASS | `workflowNullableObjectReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B477 PASS | B477 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B477 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `any` returning-Activity `with` batch B478

The `any` returning-Activity `with` owner has a complete positive and negative
pair. The dynamic result is materialized into the consuming Activity on
source-backed VM and generated-native paths. An incompatible string argument
is rejected during semantic analysis before IR/native publication; formatter
and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyReturningActivityWith.vj` | `test-workflow-source-vm-any-returning-activity-with` 12/12 PASS | `test_workflow_any_returning_activity_with_native.sh` PASS | `workflowAnyReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B478 PASS | B478 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B478 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-array returning-Activity `with` batch B479

The nullable-array returning-Activity `with` owner has a complete positive
and negative pair. Returning `[int?]` data is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
string argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayReturningActivityWith.vj` | `test-workflow-source-vm-nullable-array-returning-activity-with` 12/12 PASS | `test_workflow_nullable_array_returning_activity_with_native.sh` PASS | `workflowNullableArrayReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B479 PASS | B479 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B479 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[int]` returning-Activity `with` batch B480

The `[int]` returning-Activity `with` owner has a complete positive and
negative pair. Returning integer-array data is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
string argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayReturningActivityWith.vj` | `test-workflow-source-vm-int-array-returning-activity-with` 12/12 PASS | `test_workflow_int_array_returning_activity_with_native.sh` PASS | `workflowIntArrayReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B480 PASS | B480 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B480 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[float]` returning-Activity `with` batch B481

The `[float]` returning-Activity `with` owner has a complete positive and
negative pair. Returning float-array data is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
string argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayReturningActivityWith.vj` | `test-workflow-source-vm-float-array-returning-activity-with` 12/12 PASS | `test_workflow_float_array_returning_activity_with_native.sh` PASS | `workflowFloatArrayReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B481 PASS | B481 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B481 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[bool]` returning-Activity `with` batch B482

The `[bool]` returning-Activity `with` owner has a complete positive and
negative pair. Returning boolean-array data is materialized into the
consuming Activity on source-backed VM and generated-native paths. An
incompatible string argument is rejected during semantic analysis before
IR/native publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayReturningActivityWith.vj` | `test-workflow-source-vm-bool-array-returning-activity-with` 12/12 PASS | `test_workflow_bool_array_returning_activity_with_native.sh` PASS | `workflowBoolArrayReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B482 PASS | B482 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B482 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[string]` returning-Activity `with` batch B483

The `[string]` returning-Activity `with` owner has a complete positive and
negative pair. Returning string-array data is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
string argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayReturningActivityWith.vj` | `test-workflow-source-vm-string-array-returning-activity-with` 12/12 PASS | `test_workflow_string_array_returning_activity_with_native.sh` PASS | `workflowStringArrayReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B483 PASS | B483 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B483 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[object]` returning-Activity `with` batch B484

The `[object]` returning-Activity `with` owner has a complete positive and
negative pair. Returning object-array data is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
string argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayReturningActivityWith.vj` | `test-workflow-source-vm-object-array-returning-activity-with` 12/12 PASS | `test_workflow_object_array_returning_activity_with_native.sh` PASS | `workflowObjectArrayReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B484 PASS | B484 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B484 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nested `[int]` returning-Activity `with` batch B485

The nested `[int]` returning-Activity `with` owner has a complete positive and
negative pair. Returning nested integer-array data is materialized into the
consuming Activity on source-backed VM and generated-native paths. An
incompatible string argument is rejected during semantic analysis before
IR/native publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayReturningActivityWith.vj` | `test-workflow-source-vm-nested-int-array-returning-activity-with` 12/12 PASS | `test_workflow_nested_int_array_returning_activity_with_native.sh` PASS | `workflowNestedIntArrayReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B485 PASS | B485 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B485 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Named-schema returning-Activity `with` batch B486

The named-schema returning-Activity `with` owner has a complete positive and
negative pair. Returning named-schema data is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
string argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNamedSchemaReturningActivityWith.vj` | `test-workflow-source-vm-named-schema-returning-activity-with` 12/12 PASS | `test_workflow_named_schema_returning_activity_with_native.sh` PASS | `workflowNamedSchemaReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B486 PASS | B486 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B486 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Generic-schema returning-Activity `with` batch B487

The generic-schema returning-Activity `with` owner has a complete positive and
negative pair. Returning `Envelope<Order>` data is materialized into the
consuming Activity with substituted generic identity preserved on source-backed
VM and generated-native paths. An incompatible string argument is rejected
during semantic analysis before IR/native publication; formatter and native
LSP positive/negative cases pass. The native gate script was also restored to
executable mode so its canonical direct invocation is valid.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericSchemaReturningActivityWith.vj` | `test-workflow-source-vm-generic-schema-returning-activity-with` 12/12 PASS | `test_workflow_generic_schema_returning_activity_with_native.sh` PASS (direct executable invocation) | `workflowGenericSchemaReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B487 PASS | B487 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B487 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Generic-alias-schema returning-Activity `with` batch B488

The generic-alias-schema returning-Activity `with` owner has a complete
positive and negative pair. Returning aliased generic-schema data is
materialized into the consuming Activity with substituted identity preserved
on source-backed VM and generated-native paths. An incompatible string
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass. The native gate script
was restored to executable mode so its canonical direct invocation is valid.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericAliasSchemaReturningActivityWith.vj` | `test-workflow-source-vm-generic-alias-schema-returning-activity-with` 12/12 PASS | `test_workflow_generic_alias_schema_returning_activity_with_native.sh` PASS (direct executable invocation) | `workflowGenericAliasSchemaReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B488 PASS | B488 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B488 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported-schema returning-Activity `with` batch B489

The imported-schema returning-Activity `with` owner has a complete positive
and negative pair. Returning imported schema data is materialized into the
consuming Activity with imported identity preserved on source-backed VM and
generated-native paths. An incompatible string argument is rejected during
semantic analysis before IR/native publication; formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedSchemaReturningActivityWith.vj` | `test-workflow-source-vm-imported-schema-returning-activity-with` 12/12 PASS | `test_workflow_imported_schema_returning_activity_with_native.sh` PASS | `workflowImportedSchemaReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B489 PASS | B489 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B489 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `any[]` returning-Activity `with` batch B490

The `any[]` returning-Activity `with` owner has a complete positive and
negative pair. Returning dynamic array data is materialized into the consuming
Activity on source-backed VM and generated-native paths. An incompatible
string argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayReturningActivityWith.vj` | `test-workflow-source-vm-any-array-returning-activity-with` 12/12 PASS | `test_workflow_any_array_returning_activity_with_native.sh` PASS | `workflowAnyArrayReturningActivityWithInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B490 PASS | B490 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B490 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Named-schema helper `with` Activity batch B491

The named-schema pure-evaluator/helper `with` Activity owner has a complete
positive and negative pair. `makeCustomer(41) -> Customer` materializes
canonical JSON for the consuming Activity with named-schema identity preserved
on source-backed VM and generated-native paths. An invalid helper argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass. The native gate script was restored to
executable mode so its canonical direct invocation is valid.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNamedSchemaHelperWithActivity.vj` | `test-workflow-source-vm-named-schema-helper-with-activity` 12/12 PASS | `test_workflow_named_schema_helper_with_activity_native.sh` PASS (direct executable invocation) | `workflowNamedSchemaHelperWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected Customer, got int`) | positive + invalid B491 PASS | B491 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B491 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported named-schema helper `with` Activity batch B492

The imported named-schema pure-evaluator/helper `with` Activity owner has a
complete positive and negative pair. `makeCustomer(41) -> ImportedCustomer`
materializes canonical JSON for the consuming Activity with imported
named-schema identity preserved on source-backed VM and generated-native paths.
An invalid helper argument is rejected during semantic analysis before
IR/native publication; formatter and native LSP positive/negative cases pass.
The native gate script was restored to executable mode so its canonical direct
invocation is valid.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedSchemaHelperWithActivity.vj` | `test-workflow-source-vm-imported-schema-helper-with-activity` 12/12 PASS | `test_workflow_imported_schema_helper_with_activity_native.sh` PASS (direct executable invocation) | `workflowImportedSchemaHelperWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedCustomer, got int`) | positive + invalid B492 PASS | B492 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B492 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Generic-schema helper `with` Activity batch B493

The generic/applied-schema pure-evaluator/helper `with` Activity owner has a
complete positive and negative pair. `makeEnvelope(41) -> Envelope<Order>`
materializes canonical JSON for the consuming Activity with applied generic
identity preserved on source-backed VM and generated-native paths. An invalid
helper argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass. The
native gate script was restored to executable mode so its canonical direct
invocation is valid.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericSchemaHelperWithActivity.vj` | `test-workflow-source-vm-generic-schema-helper-with-activity` 12/12 PASS | `test_workflow_generic_schema_helper_with_activity_native.sh` PASS (direct executable invocation) | `workflowGenericSchemaHelperWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected Envelope<Order>, got int`) | positive + invalid B493 PASS | B493 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B493 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Generic-alias-schema helper `with` Activity batch B494

The alias-resolved-schema pure-evaluator/helper `with` Activity owner has a
complete positive and negative pair. `makeEnvelope(41) -> EnvelopeAlias<Order>`
materializes canonical JSON for the consuming Activity with alias-resolved
identity preserved on source-backed VM and generated-native paths. An invalid
helper argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass. The
native gate script was restored to executable mode so its canonical direct
invocation is valid.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericAliasSchemaHelperWithActivity.vj` | `test-workflow-source-vm-generic-alias-schema-helper-with-activity` 12/12 PASS | `test_workflow_generic_alias_schema_helper_with_activity_native.sh` PASS (direct executable invocation) | `workflowGenericAliasSchemaHelperWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected Envelope<Order>, got int`) | positive + invalid B494 PASS | B494 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B494 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[float]` input declaration batch B495

The `[float]` host-input declaration owner has a complete positive and
negative pair. The declared array resolver accepts the host JSON array on
source-backed VM and generated-native paths. A string-element mismatch is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayInputWithActivity.vj` | `test-workflow-source-vm-float-array-input-with-activity` 12/12 PASS | `test_workflow_float_array_input_with_activity_native.sh` PASS | `workflowFloatArrayInputWithActivityInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected float, got string`) | positive + invalid B495 PASS | B495 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B495 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nested/fixed-array input declaration batch B496

The nested `[[int]]` host-input declaration owner has a complete positive and
negative pair. The declared nested array resolver accepts the host JSON array
on source-backed VM and generated-native paths. A nested string-element
mismatch is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayInputWithActivity.vj` | `test-workflow-source-vm-nested-int-array-input-with-activity` 12/12 PASS | `test_workflow_nested_int_array_input_with_activity_native.sh` PASS | `workflowNestedIntArrayInputWithActivityInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected int, got string`) | positive + invalid B496 PASS | B496 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B496 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[object]` input declaration batch B497

The `[object]` host-input declaration owner has a complete positive and
negative pair. The declared object-array resolver accepts the host JSON array
on source-backed VM and generated-native paths. An integer-element mismatch is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayInputWithActivity.vj` | `test-workflow-source-vm-object-array-input-with-activity` 12/12 PASS | `test_workflow_object_array_input_with_activity_native.sh` PASS | `workflowObjectArrayInputWithActivityInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected object, got int`) | positive + invalid B497 PASS | B497 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B497 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[string]` input declaration batch B498

The `[string]` host-input declaration owner has a complete positive and
negative pair. The declared string-array resolver accepts the host JSON array
on source-backed VM and generated-native paths. An integer-element mismatch is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayInputWithActivity.vj` | `test-workflow-source-vm-string-array-input-with-activity` 12/12 PASS | `test_workflow_string_array_input_with_activity_native.sh` PASS | `workflowStringArrayInputWithActivityInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected string, got int`) | positive + invalid B498 PASS | B498 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B498 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[bool]` input declaration batch B499

The `[bool]` host-input declaration owner has a complete positive and negative
pair. The declared boolean-array resolver accepts the host JSON array on
source-backed VM and generated-native paths. A string-element mismatch is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayInputWithActivity.vj` | `test-workflow-source-vm-bool-array-input-with-activity` 12/12 PASS | `test_workflow_bool_array_input_with_activity_native.sh` PASS | `workflowBoolArrayInputWithActivityInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected bool, got string`) | positive + invalid B499 PASS | B499 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B499 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Integer returning-Activity `output` batch B500

The integer returning-Activity `output` owner has a complete positive and
negative pair. Returning Activity result `42` reaches `output` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass. The native gate script was restored to
executable mode so its canonical direct invocation is valid.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerReturningActivityOutput.vj` | `test-workflow-source-vm-integer-returning-activity-output` 12/12 PASS | `test_workflow_integer_returning_activity_output_native.sh` PASS (direct executable invocation) | `workflowIntegerReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B500 PASS | B500 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B500 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Float returning-Activity `output` batch B501

The float returning-Activity `output` owner has a complete positive and
negative pair. Returning float result reaches `output` on source-backed VM and
generated-native paths. An incompatible string Activity argument is rejected
during semantic analysis before IR/native publication; formatter and native
LSP positive/negative cases pass. The native gate script was restored to
executable mode so its canonical direct invocation is valid.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatReturningActivityOutput.vj` | `test-workflow-source-vm-float-returning-activity-output` 12/12 PASS | `test_workflow_float_returning_activity_output_native.sh` PASS (direct executable invocation) | `workflowFloatReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`) | positive + invalid B501 PASS | B501 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B501 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Boolean returning-Activity `output` batch B502

The boolean returning-Activity `output` owner now has a complete positive and
negative pair. Returning boolean result reaches `output` on source-backed VM
and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass. The missing canonical negative
workflow/LSP fixtures were added and verified.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanReturningActivityOutput.vj` | `test-workflow-source-vm-boolean-returning-activity-output` 12/12 PASS | `test_workflow_boolean_returning_activity_output_native.sh` PASS | `workflowBooleanReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B502 PASS | B502 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B502 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## String returning-Activity `output` batch B503

The string returning-Activity `output` owner has a complete positive and
negative pair. Returning string result reaches `output` on source-backed VM
and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringReturningActivityOutput.vj` | `test-workflow-source-vm-string-returning-activity-output` 12/12 PASS | `test_workflow_string_returning_activity_output_native.sh` PASS | `workflowStringReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B503 PASS | B503 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B503 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Null returning-Activity `output` batch B504

The null returning-Activity `output` owner now has a complete positive and
negative pair. Returning null result reaches `output` on source-backed VM and
generated-native paths. An incompatible string Activity argument is rejected
during semantic analysis before IR/native publication; formatter and native
LSP positive/negative cases pass. The missing canonical negative workflow/LSP
fixtures were added and verified.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullReturningActivityOutput.vj` | `test-workflow-source-vm-null-returning-activity-output` 12/12 PASS | `test_workflow_null_returning_activity_output_native.sh` PASS | `workflowNullReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B504 PASS | B504 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B504 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-scalar returning-Activity `output` batch B505

The nullable-scalar returning-Activity `output` owner has a complete positive
and negative pair. Returning nullable scalar result reaches `output` on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableScalarReturningActivityOutput.vj` | `test-workflow-source-vm-nullable-scalar-returning-activity-output` 12/12 PASS | `test_workflow_nullable_scalar_returning_activity_output_native.sh` PASS | `workflowNullableScalarReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B505 PASS | B505 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B505 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-object returning-Activity `output` batch B506

The nullable-object returning-Activity `output` owner has a complete positive
and negative pair. Returning nullable object result reaches `output` on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableObjectReturningActivityOutput.vj` | `test-workflow-source-vm-nullable-object-returning-activity-output` 12/12 PASS | `test_workflow_nullable_object_returning_activity_output_native.sh` PASS | `workflowNullableObjectReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B506 PASS | B506 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B506 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-array returning-Activity `output` batch B507

The nullable-array returning-Activity `output` owner has a complete positive
and negative pair. Returning nullable-array result reaches `output` on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayReturningActivityOutput.vj` | `test-workflow-source-vm-nullable-array-returning-activity-output` 12/12 PASS | `test_workflow_nullable_array_returning_activity_output_native.sh` PASS | `workflowNullableArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B507 PASS | B507 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B507 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[int]` returning-Activity `output` batch B508

The `[int]` returning-Activity `output` owner has a complete positive and
negative pair. Returning integer-array result reaches `output` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntArrayReturningActivityOutput.vj` | `test-workflow-source-vm-int-array-returning-activity-output` 12/12 PASS | `test_workflow_int_array_returning_activity_output_native.sh` PASS | `workflowIntArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B508 PASS | B508 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B508 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[float]` returning-Activity `output` batch B509

The `[float]` returning-Activity `output` owner has a complete positive and
negative pair. Returning float-array result reaches `output` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayReturningActivityOutput.vj` | `test-workflow-source-vm-float-array-returning-activity-output` 12/12 PASS | `test_workflow_float_array_returning_activity_output_native.sh` PASS | `workflowFloatArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B509 PASS | B509 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B509 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[bool]` returning-Activity `output` batch B510

The `[bool]` returning-Activity `output` owner has a complete positive and
negative pair. Returning boolean-array result reaches `output` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayReturningActivityOutput.vj` | `test-workflow-source-vm-bool-array-returning-activity-output` 12/12 PASS | `test_workflow_bool_array_returning_activity_output_native.sh` PASS | `workflowBoolArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B510 PASS | B510 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B510 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[string]` returning-Activity `output` batch B511

The `[string]` returning-Activity `output` owner has a complete positive and
negative pair. Returning string-array result reaches `output` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayReturningActivityOutput.vj` | `test-workflow-source-vm-string-array-returning-activity-output` 12/12 PASS | `test_workflow_string_array_returning_activity_output_native.sh` PASS | `workflowStringArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B511 PASS | B511 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B511 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[object]` returning-Activity `output` batch B512

The `[object]` returning-Activity `output` owner has a complete positive and
negative pair. Returning object-array result reaches `output` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayReturningActivityOutput.vj` | `test-workflow-source-vm-object-array-returning-activity-output` 12/12 PASS | `test_workflow_object_array_returning_activity_output_native.sh` PASS | `workflowObjectArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B512 PASS | B512 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B512 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nested `[[int]]` returning-Activity `output` batch B513

The nested `[[int]]` returning-Activity `output` owner has a complete positive
and negative pair. Returning nested integer-array result reaches `output` on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayReturningActivityOutput.vj` | `test-workflow-source-vm-nested-int-array-returning-activity-output` 12/12 PASS | `test_workflow_nested_int_array_returning_activity_output_native.sh` PASS | `workflowNestedIntArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B513 PASS | B513 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B513 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Object returning-Activity `output` batch B514

The object returning-Activity `output` owner has a complete positive and
negative pair. Returning object result reaches `output` as canonical JSON on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectReturningActivityOutput.vj` | `test-workflow-source-vm-object-returning-activity-output` 12/12 PASS | `test_workflow_object_returning_activity_output_native.sh` PASS | `workflowObjectReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B514 PASS | B514 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B514 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `any` returning-Activity `output` batch B515

The `any` returning-Activity `output` owner has a complete positive and
negative pair. Returning dynamic result reaches `output` unchanged on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyReturningActivityOutput.vj` | `test-workflow-source-vm-any-returning-activity-output` 12/12 PASS | `test_workflow_any_returning_activity_output_native.sh` PASS | `workflowAnyReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B515 PASS | B515 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B515 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `any[]` returning-Activity `output` batch B516

The `any[]` returning-Activity `output` owner has a complete positive and
negative pair. Returning dynamic-array result reaches `output` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayReturningActivityOutput.vj` | `test-workflow-source-vm-any-array-returning-activity-output` 12/12 PASS | `test_workflow_any_array_returning_activity_output_native.sh` PASS | `workflowAnyArrayReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B516 PASS | B516 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B516 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `any[]` returning-Activity `artifact` batch B517

The `any[]` returning-Activity `artifact` owner has a complete positive and
negative pair. Returning dynamic-array result reaches `artifact` on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-any-array-returning-activity-artifact` 12/12 PASS | `test_workflow_any_array_returning_activity_artifact_native.sh` PASS | `workflowAnyArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B517 PASS | B517 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B517 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `any` returning-Activity `artifact` batch B518

The `any` returning-Activity `artifact` owner has a complete positive and
negative pair. Returning dynamic result reaches `artifact` unchanged on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAnyReturningActivityArtifact.vj` | `test-workflow-source-vm-any-returning-activity-artifact` 12/12 PASS | `test_workflow_any_returning_activity_artifact_native.sh` PASS | `workflowAnyReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B518 PASS | B518 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B518 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Boolean returning-Activity `artifact` batch B519

The boolean returning-Activity `artifact` owner has a complete positive and
negative pair. Returning boolean result reaches `artifact` on source-backed VM
and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanReturningActivityArtifact.vj` | `test-workflow-source-vm-boolean-returning-activity-artifact` 12/12 PASS | `test_workflow_boolean_returning_activity_artifact_native.sh` PASS | `workflowBooleanReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B519 PASS | B519 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B519 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Float returning-Activity `artifact` batch B520

The float returning-Activity `artifact` owner has a complete positive and
negative pair. Returning float result reaches `artifact` on source-backed VM
and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatReturningActivityArtifact.vj` | `test-workflow-source-vm-float-returning-activity-artifact` 12/12 PASS | `test_workflow_float_returning_activity_artifact_native.sh` PASS | `workflowFloatReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`) | positive + invalid B520 PASS | B520 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B520 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[bool]` returning-Activity `artifact` batch B521

The `[bool]` returning-Activity `artifact` owner has a complete positive and
negative pair. Returning boolean-array result reaches `artifact` on
source-backed VM and generated-native paths. An incompatible string Activity
argument is rejected during semantic analysis before IR/native publication;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBoolArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-bool-array-returning-activity-artifact` 12/12 PASS | `test_workflow_bool_array_returning_activity_artifact_native.sh` PASS | `workflowBoolArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B521 PASS | B521 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B521 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[float]` returning-Activity `artifact` batch B522

The `[float]` returning-Activity `artifact` owner has a complete positive and
negative pair. Returning float-array result reaches `artifact` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-float-array-returning-activity-artifact` 12/12 PASS | `test_workflow_float_array_returning_activity_artifact_native.sh` PASS | `workflowFloatArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B522 PASS | B522 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B522 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[string]` returning-Activity `artifact` batch B523

The `[string]` returning-Activity `artifact` owner has a complete positive and
negative pair. Returning string-array result reaches `artifact` on source-backed
VM and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-string-array-returning-activity-artifact` 12/12 PASS | `test_workflow_string_array_returning_activity_artifact_native.sh` PASS | `workflowStringArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B523 PASS | B523 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B523 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## `[object]` returning-Activity `artifact` batch B524

The `[object]` returning-Activity `artifact` owner has a complete positive and
negative pair. Returning object-array result reaches `artifact` as canonical
JSON on source-backed VM and generated-native paths. An incompatible string
Activity argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-object-array-returning-activity-artifact` 12/12 PASS | `test_workflow_object_array_returning_activity_artifact_native.sh` PASS | `workflowObjectArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B524 PASS | B524 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B524 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nested `[[int]]` returning-Activity `artifact` batch B525

The nested `[[int]]` returning-Activity `artifact` owner has a complete
positive and negative pair. Returning nested integer-array result reaches
`artifact` as canonical JSON on source-backed VM and generated-native paths. An
incompatible string Activity argument is rejected during semantic analysis
before IR/native publication; formatter and native LSP positive/negative cases
pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedIntArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-nested-int-array-returning-activity-artifact` 12/12 PASS | `test_workflow_nested_int_array_returning_activity_artifact_native.sh` PASS | `workflowNestedIntArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B525 PASS | B525 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B525 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-scalar returning-Activity `artifact` batch B526

The nullable-scalar returning-Activity `artifact` owner has a complete
positive and negative pair. Returning nullable scalar result reaches
`artifact` on source-backed VM and generated-native paths. An incompatible
string Activity argument is rejected during semantic analysis before
IR/native publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableScalarReturningActivityArtifact.vj` | `test-workflow-source-vm-nullable-scalar-returning-activity-artifact` 12/12 PASS | `test_workflow_nullable_scalar_returning_activity_artifact_native.sh` PASS | `workflowNullableScalarReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B526 PASS | B526 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B526 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-object returning-Activity `artifact` batch B527

The nullable-object returning-Activity `artifact` owner has a complete
positive and negative pair. Returning nullable object result reaches
`artifact` on source-backed VM and generated-native paths. An incompatible
string Activity argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableObjectReturningActivityArtifact.vj` | `test-workflow-source-vm-nullable-object-returning-activity-artifact` 12/12 PASS | `test_workflow_nullable_object_returning_activity_artifact_native.sh` PASS | `workflowNullableObjectReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B527 PASS | B527 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B527 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-array returning-Activity `artifact` batch B528

The nullable-array returning-Activity `artifact` owner has a complete
positive and negative pair. Returning nullable array result reaches
`artifact` on source-backed VM and generated-native paths. An incompatible
string Activity argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableArrayReturningActivityArtifact.vj` | `test-workflow-source-vm-nullable-array-returning-activity-artifact` 12/12 PASS | `test_workflow_nullable_array_returning_activity_artifact_native.sh` PASS | `workflowNullableArrayReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B528 PASS | B528 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B528 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Object returning-Activity `artifact` batch B529

The object returning-Activity `artifact` owner has a complete positive and
negative pair. Returning object result reaches `artifact` on source-backed VM
and generated-native paths. An incompatible string Activity argument is
rejected during semantic analysis before IR/native publication; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowObjectReturningActivityArtifact.vj` | `test-workflow-source-vm-object-returning-activity-artifact` 12/12 PASS | `test_workflow_object_returning_activity_artifact_native.sh` PASS | `workflowObjectReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B529 PASS | B529 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B529 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic returning-Activity `publish` batch B530

The recursive-nullable-generic returning-Activity `publish` owner has a
complete positive and negative pair. A returning `Tree<int>?` result reaches
`publish` on source-backed VM and generated-native paths. An incompatible
string Activity argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericReturningActivityPublish.vj` | `test-workflow-source-vm-recursive-nullable-generic-returning-activity-publish` 12/12 PASS | `test_workflow_recursive_nullable_generic_returning_activity_publish_native.sh` PASS | `workflowRecursiveNullableGenericReturningActivityPublishInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B530 PASS | B530 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B530 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic returning-Activity `artifact` batch B531

The recursive-nullable-generic returning-Activity `artifact` owner has a
complete positive and negative pair. A returning `Tree<int>?` result reaches
`artifact` on source-backed VM and generated-native paths. An incompatible
string Activity argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericReturningActivityArtifact.vj` | `test-workflow-source-vm-recursive-nullable-generic-returning-activity-artifact` 12/12 PASS | `test_workflow_recursive_nullable_generic_returning_activity_artifact_native.sh` PASS | `workflowRecursiveNullableGenericReturningActivityArtifactInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B531 PASS | B531 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B531 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable returning-Activity `output` batch B532

The recursive-nullable returning-Activity `output` owner has a complete
positive and negative pair. A returning nullable recursive value reaches
`output` on source-backed VM and generated-native paths. An incompatible
string Activity argument is rejected during semantic analysis before IR/native
publication; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableReturningActivityOutput.vj` | `test-workflow-source-vm-recursive-nullable-returning-activity-output` 12/12 PASS | `test_workflow_recursive_nullable_returning_activity_output_native.sh` PASS | `workflowRecursiveNullableReturningActivityOutputInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`) | positive + invalid B532 PASS | B532 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B532 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic host `publish` batch B533

The recursive-nullable-generic host `publish` owner has a complete positive
and negative pair. A host-produced recursive nullable value reaches `publish`
on source-backed VM and generated-native paths. The invalid fixture is rejected
during semantic analysis before IR/native publication with the owning
`Undefined variable 'missing'` diagnostic; formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericHostPublish.vj` | `test-workflow-source-vm-recursive-nullable-generic-host-publish` 12/12 PASS | `test_workflow_recursive_nullable_generic_host_publish_native.sh` PASS | `workflowRecursiveNullableGenericHostPublishInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B533 PASS | B533 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B533 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic host `artifact` batch B534

The recursive-nullable-generic host `artifact` owner has a complete positive
and negative pair. A host-produced recursive nullable value reaches `artifact`
on source-backed VM and generated-native paths. The invalid fixture is
rejected during semantic analysis before IR/native publication with the owning
`Undefined variable 'missing'` diagnostic; formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericHostArtifact.vj` | `test-workflow-source-vm-recursive-nullable-generic-host-artifact` 12/12 PASS | `test_workflow_recursive_nullable_generic_host_artifact_native.sh` PASS | `workflowRecursiveNullableGenericHostArtifactInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B534 PASS | B534 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B534 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic host `output` batch B535

The recursive-nullable-generic host `output` owner has a complete positive and
negative pair. A host-produced recursive nullable value reaches `output` on
source-backed VM and generated-native paths. The invalid fixture is rejected
during semantic analysis before IR/native publication with the owning
`Undefined variable 'missing'` diagnostic; formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericHostOutput.vj` | `test-workflow-source-vm-recursive-nullable-generic-host-output` 12/12 PASS | `test_workflow_recursive_nullable_generic_host_output_native.sh` PASS | `workflowRecursiveNullableGenericHostOutputInvalid.vj` rejected during semantic analysis (`Undefined variable 'missing'`) | positive + invalid B535 PASS | B535 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B535 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic evaluator `output` batch B536

The recursive-nullable-generic evaluator `output` owner has a complete
positive and negative pair. The evaluator result reaches `output` on
source-backed VM and generated-native paths. An invalid field value is
rejected during semantic analysis before IR/native publication with the owning
`Field type mismatch: expected int?, got string` diagnostic; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericEvaluatorOutput.vj` | `test-workflow-source-vm-recursive-nullable-generic-evaluator-output` 12/12 PASS | `test_workflow_recursive_nullable_generic_evaluator_output_native.sh` PASS | `workflowRecursiveNullableGenericEvaluatorOutputInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B536 PASS | B536 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B536 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic evaluator `artifact` batch B537

The recursive-nullable-generic evaluator `artifact` owner has a complete
positive and negative pair. The evaluator result reaches `artifact` on
source-backed VM and generated-native paths. An invalid field value is
rejected during semantic analysis before IR/native publication with the owning
`Field type mismatch: expected int?, got string` diagnostic; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericEvaluatorArtifact.vj` | `test-workflow-source-vm-recursive-nullable-generic-evaluator-artifact` 12/12 PASS | `test_workflow_recursive_nullable_generic_evaluator_artifact_native.sh` PASS | `workflowRecursiveNullableGenericEvaluatorArtifactInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B537 PASS | B537 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B537 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic static `output` batch B538

The recursive-nullable-generic static `output` owner has a complete positive
and negative pair. A statically produced recursive nullable value reaches
`output` on source-backed VM and generated-native paths. An invalid field value
is rejected during semantic analysis before IR/native publication with the
owning `Field type mismatch: expected int?, got string` diagnostic; formatter
and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericStaticOutput.vj` | `test-workflow-source-vm-recursive-nullable-generic-static-output` 12/12 PASS | `test_workflow_recursive_nullable_generic_static_output_native.sh` PASS | `workflowRecursiveNullableGenericStaticOutputInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B538 PASS | B538 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B538 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable static `artifact` batch B539

The recursive-nullable static `artifact` owner has a complete positive and
negative pair. A statically produced recursive nullable value reaches
`artifact` on source-backed VM and generated-native paths. An invalid field
value is rejected during semantic analysis before IR/native publication with
the owning `Field type mismatch: expected int?, got string` diagnostic;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableStaticArtifact.vj` | `test-workflow-source-vm-recursive-nullable-static-artifact` 12/12 PASS | `test_workflow_recursive_nullable_static_artifact_native.sh` PASS | `workflowRecursiveNullableStaticArtifactInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B539 PASS | B539 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B539 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable static `publish` batch B540

The recursive-nullable static `publish` owner has a complete positive and
negative pair. A statically produced recursive nullable value reaches
`publish` on source-backed VM and generated-native paths. An invalid field
value is rejected during semantic analysis before IR/native publication with
the owning `Field type mismatch: expected int?, got string` diagnostic;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableStaticPublish.vj` | `test-workflow-source-vm-recursive-nullable-static-publish` 12/12 PASS | `test_workflow_recursive_nullable_static_publish_native.sh` PASS | `workflowRecursiveNullableStaticPublishInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B540 PASS | B540 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B540 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic returning-Activity base batch B541

The recursive-nullable-generic returning-Activity base owner has a complete
positive and negative pair. A returning `Tree<int>?` value reaches its
Activity consumer on source-backed VM and generated-native paths. An invalid
`Tree<string>?` result is rejected during semantic analysis before IR/native
publication with the owning `Argument 1 type mismatch: expected Tree<int>?,
got Tree<string>?` diagnostic; formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericReturningActivity.vj` | `test-workflow-source-vm-recursive-nullable-generic-returning-activity` 12/12 PASS | `test_workflow_recursive_nullable_generic_returning_activity_native.sh` PASS | `workflowRecursiveNullableGenericReturningActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected Tree<int>?, got Tree<string>?`) | positive + invalid B541 PASS | B541 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B541 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic input Activity argument batch B542

The recursive-nullable-generic input Activity argument owner has a complete
positive and negative pair. A nullable imported recursive generic input is
validated and delivered to the Activity on source-backed VM and generated-
native paths. The incompatible generic argument is rejected during semantic
analysis before IR/native publication with the owning `Argument 1 type
mismatch: expected ImportedTree<string>?, got ImportedTree<int>?` diagnostic;
formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericInputActivityArgument.vj` | `test-workflow-source-vm-recursive-nullable-generic-input-activity-argument` 12/12 PASS | `test_workflow_recursive_nullable_generic_input_activity_argument_native.sh` PASS | `workflowRecursiveNullableGenericInputActivityArgumentInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedTree<string>?, got ImportedTree<int>?`) | positive + invalid B542 PASS | B542 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B542 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Recursive-nullable-generic input `with` Activity batch B543

The recursive-nullable-generic input `with` Activity owner has a complete
positive and negative pair. A nullable imported recursive generic input is
validated and passed through `with` to the Activity on source-backed VM and
generated-native paths. The incompatible generic argument is rejected during
semantic analysis before IR/native publication with the owning `Argument 1
type mismatch: expected ImportedTree<int>?, got ImportedTree<string>?`
diagnostic; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveNullableGenericInputWithActivity.vj` | `test-workflow-source-vm-recursive-nullable-generic-input-with-activity` 12/12 PASS | `test_workflow_recursive_nullable_generic_input_with_activity_native.sh` PASS | `workflowRecursiveNullableGenericInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedTree<int>?, got ImportedTree<string>?`) | positive + invalid B543 PASS | B543 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B543 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Dynamic recursive-nullable-generic Activity argument batch B544

The dynamic recursive-nullable-generic Activity argument owner has a complete
positive and negative pair. A dynamically selected nullable recursive generic
field is validated and delivered to the Activity on source-backed VM and
generated-native paths. The incompatible field value is rejected during
semantic analysis before IR/native publication with the owning `Field type
mismatch: expected int?, got string` diagnostic; formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicRecursiveNullableGenericActivityArgument.vj` | `test-workflow-source-vm-dynamic-recursive-nullable-generic-activity-argument` 12/12 PASS | `test_workflow_dynamic_recursive_nullable_generic_activity_argument_native.sh` PASS | `workflowDynamicRecursiveNullableGenericActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B544 PASS | B544 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B544 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported recursive-nullable-generic Activity argument batch B545

The imported recursive-nullable-generic Activity argument owner has a
complete positive and negative pair. An imported nullable recursive generic
value is validated and delivered to the Activity on source-backed VM and
generated-native paths. The invalid dynamic selector is rejected during
semantic analysis before IR/native publication with the owning `Array index
must be integer` diagnostic; formatter and native LSP positive/negative cases
pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedRecursiveNullableGenericActivityArgument.vj` | `test-workflow-source-vm-imported-recursive-nullable-generic-activity-argument` 12/12 PASS | `test_workflow_imported_recursive_nullable_generic_activity_argument_native.sh` PASS | `workflowImportedRecursiveNullableGenericActivityArgumentInvalid.vj` rejected during semantic analysis (`Array index must be integer`) | positive + invalid B545 PASS | B545 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B545 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Dynamic recursive-nullable-generic schema-result sinks batch B546

The dynamic recursive-nullable-generic schema-result sink owner has a
complete positive and negative pair. A dynamically projected nullable
recursive generic result reaches the declared sinks on source-backed VM and
generated-native paths. The incompatible projected value is rejected during
semantic analysis before IR/native publication with the owning `Field type
mismatch: expected int?, got string` diagnostic; formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicRecursiveNullableGenericSchemaResultSinks.vj` | `test-workflow-source-vm-dynamic-recursive-nullable-generic-schema-result-sinks` 12/12 PASS | `test_workflow_dynamic_recursive_nullable_generic_schema_result_sinks_native.sh` PASS | `workflowDynamicRecursiveNullableGenericSchemaResultSinksInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B546 PASS | B546 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B546 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported recursive-nullable-generic schema-result sinks batch B547

The imported recursive-nullable-generic schema-result sink owner has a
complete positive and negative pair. Imported nullable recursive generic
results reach the declared sinks on source-backed VM and generated-native
paths. Invalid dynamic selectors are rejected during semantic analysis before
IR/native publication with the owning `Array index must be integer` diagnostic
for all three invalid sink paths; formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedRecursiveNullableGenericSchemaResultSinks.vj` | `test-workflow-source-vm-imported-recursive-nullable-generic-schema-result-sinks` 12/12 PASS | `test_workflow_imported_recursive_nullable_generic_schema_result_sinks_native.sh` PASS | `workflowImportedRecursiveNullableGenericSchemaResultSinksInvalid.vj` rejected during semantic analysis (three `Array index must be integer` diagnostics) | positive + invalid B547 PASS | B547 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B547 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Dynamic nullable-generic Activity argument batch B548

The dynamic nullable-generic Activity argument owner has a complete positive
and negative pair. A dynamically selected nullable generic array element is
validated and delivered to the Activity on source-backed VM and generated-
native paths. The incompatible element is rejected during semantic analysis
before IR/native publication with the owning `Array element type mismatch:
expected int?, got string` diagnostic; formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicNullableGenericActivityArgument.vj` | `test-workflow-source-vm-dynamic-nullable-generic-activity-argument` 12/12 PASS | `test_workflow_dynamic_nullable_generic_activity_argument_native.sh` PASS | `workflowDynamicNullableGenericActivityArgumentInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected int?, got string`) | positive + invalid B548 PASS | B548 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B548 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported nullable-generic input Activity argument batch B549

The imported nullable-generic input Activity argument owner has a complete
positive and negative pair. An imported nullable generic envelope is
validated and delivered to the Activity on source-backed VM and generated-
native paths. The incompatible generic argument is rejected during semantic
analysis before IR/native publication with the owning `Argument 1 type
mismatch: expected ImportedEnvelope<Order>?, got ImportedEnvelope<Wrong>?`
diagnostic; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableGenericInputActivityArgument.vj` | `test-workflow-source-vm-imported-nullable-generic-input-activity-argument` 12/12 PASS | `test_workflow_imported_nullable_generic_input_activity_argument_native.sh` PASS | `workflowImportedNullableGenericInputActivityArgumentInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedEnvelope<Order>?, got ImportedEnvelope<Wrong>?`) | positive + invalid B549 PASS | B549 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B549 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported nullable-generic input member Activity argument batch B550

The imported nullable-generic input member Activity argument owner has a
complete positive and negative pair. An imported nullable generic member
projection is validated and delivered to the Activity on source-backed VM and
generated-native paths. The invalid member is rejected during semantic
analysis before IR/native publication with the owning `Struct 'Order' has no
member or method 'missing'` diagnostic (and the resulting typed-argument
diagnostic); formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableGenericInputMemberActivityArgument.vj` | `test-workflow-source-vm-imported-nullable-generic-input-member-activity-argument` 12/12 PASS | `test_workflow_imported_nullable_generic_input_member_activity_native.sh` PASS | `workflowImportedNullableGenericInputMemberActivityArgumentInvalid.vj` rejected during semantic analysis (`Struct 'Order' has no member or method 'missing'`; secondary `Argument 1 type mismatch: expected int?, got error`) | positive + invalid B550 PASS | B550 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B550 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported nullable-generic input member data-sink binding batch B551

The imported nullable-generic input member data-sink binding owner has a
complete positive and negative pair. Imported nullable generic member
projections reach the declared output, publish, and artifact sinks on
source-backed VM and generated-native paths. Invalid member selectors are
rejected during semantic analysis before IR/native publication with three
owning `Struct 'Order' has no member or method 'missing'` diagnostics; formatter
and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableGenericInputMemberDataSinkBinding.vj` | `test-workflow-source-vm-imported-nullable-generic-input-member-data-sink` 12/12 PASS | `test_workflow_imported_nullable_generic_input_member_data_sink_native.sh` PASS | `workflowImportedNullableGenericInputMemberDataSinkBindingInvalid.vj` rejected during semantic analysis (three `Struct 'Order' has no member or method 'missing'` diagnostics) | positive + invalid B551 PASS | B551 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B551 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported nullable-generic input data-sink binding batch B552

The imported nullable-generic input data-sink binding owner has a complete
positive and negative pair. Imported nullable generic values reach the
declared output, publish, and artifact sinks on source-backed VM and
generated-native paths. The invalid member selector is rejected during
semantic analysis before IR/native publication with the owning `Struct
'ImportedEnvelope' has no member or method 'missing'` diagnostic; formatter
and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableGenericInputDataSinkBinding.vj` | `test-workflow-source-vm-imported-nullable-generic-input-data-sink` 12/12 PASS | `test_workflow_imported_nullable_generic_input_data_sink_native.sh` PASS | `workflowImportedNullableGenericInputDataSinkBindingInvalid.vj` rejected during semantic analysis (`Struct 'ImportedEnvelope' has no member or method 'missing'`) | positive + invalid B552 PASS | B552 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B552 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-generic evaluator sinks batch B553

The nullable-generic evaluator sink owner has a complete positive and negative
pair. A nullable generic evaluator result reaches the declared output,
publish, and artifact sinks on source-backed VM and generated-native paths.
The incompatible evaluator field is rejected during semantic analysis before
IR/native publication with the owning `Field type mismatch: expected int, got
string` diagnostic; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableGenericEvaluatorSinks.vj` | `test-workflow-source-vm-nullable-generic-evaluator-sinks` 12/12 PASS | `test_workflow_nullable_generic_evaluator_sinks_native.sh` PASS | `workflowNullableGenericEvaluatorSinksInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`) | positive + invalid B553 PASS | B553 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B553 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable-generic schema result batch B554

The nullable-generic schema result owner has a complete positive and negative
pair. A nullable generic schema result reaches the declared workflow sinks on
source-backed VM and generated-native paths. The incompatible field is
rejected during semantic analysis before IR/native publication with the owning
`Field type mismatch: expected int?, got string` diagnostic; formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableGenericSchemaResult.vj` | `test-workflow-source-vm-nullable-generic-schema-result` 12/12 PASS | `test_workflow_nullable_generic_schema_result_native.sh` PASS | `workflowNullableGenericSchemaResultInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`) | positive + invalid B554 PASS | B554 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B554 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable reduce-result Activity arguments batch B555

The nullable reduce-result Activity arguments owner has a complete positive
and negative pair. A nullable reduce result is validated and passed to the
Activity on source-backed VM and generated-native paths. The incompatible
nullable object result is rejected during semantic analysis before IR/native
publication with the owning `Argument 1 type mismatch: expected int, got
object?` diagnostic; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableReduceResultActivityArguments.vj` | `test-workflow-source-vm-nullable-reduce-result-activity-arguments` 12/12 PASS | `test_workflow_nullable_reduce_result_activity_arguments_native.sh` PASS | `workflowNullableReduceResultActivityArgumentsInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got object?`) | positive + invalid B555 PASS | B555 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B555 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported nullable reduce-result Activity arguments batch B556

The imported nullable reduce-result Activity arguments owner has a complete
positive and negative pair. An imported nullable reduce result is validated
and passed to the Activity on source-backed VM and generated-native paths. The
incompatible result shape is rejected during semantic analysis before
IR/native publication with the owning `Argument 1 type mismatch: expected
ImportedEnvelope<Order>?, got Order` diagnostic; formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableReduceResultActivityArguments.vj` | `test-workflow-source-vm-imported-nullable-reduce-result-activity-arguments` 12/12 PASS | `test_workflow_imported_nullable_reduce_result_activity_arguments_native.sh` PASS | `workflowImportedNullableReduceResultActivityArgumentsInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedEnvelope<Order>?, got Order`) | positive + invalid B556 PASS | B556 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B556 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported nullable reduce-result artifacts batch B557

The imported nullable reduce-result artifacts owner has a complete positive
and negative pair. An imported nullable reduce result reaches the artifact
sink on source-backed VM and generated-native paths. The invalid member
selector is rejected during semantic analysis before IR/native publication
with the owning `Struct 'ImportedEnvelope' has no member or method 'missing'`
diagnostic; formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableReduceResultArtifacts.vj` | `test-workflow-source-vm-imported-nullable-reduce-result-artifacts` 12/12 PASS | `test_workflow_imported_nullable_reduce_result_artifacts_native.sh` PASS | `workflowImportedNullableReduceResultArtifactsInvalid.vj` rejected during semantic analysis (`Struct 'ImportedEnvelope' has no member or method 'missing'`) | positive + invalid B557 PASS | B557 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B557 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Imported nullable reduce-result sinks batch B558

The imported nullable reduce-result sinks owner has a complete positive and
negative pair. An imported nullable reduce result reaches the declared output,
publish, and artifact sinks on source-backed VM and generated-native paths.
The invalid member selector is rejected during semantic analysis before
IR/native publication with the owning `Struct 'ImportedEnvelope' has no member
or method 'missing'` diagnostic; formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedNullableReduceResultSinks.vj` | `test-workflow-source-vm-imported-nullable-reduce-result-sinks` 12/12 PASS | `test_workflow_imported_nullable_reduce_result_sinks_native.sh` PASS | `workflowImportedNullableReduceResultSinksInvalid.vj` rejected during semantic analysis (`Struct 'ImportedEnvelope' has no member or method 'missing'`) | positive + invalid B558 PASS | B558 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B558 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Nullable reduce-result artifacts batch B559

The nullable reduce-result artifacts owner has a complete positive and
negative pair. A nullable scalar reduce result reaches the artifact sink on
source-backed VM and generated-native paths. The corrected invalid fixture
now exercises a member read on that nullable scalar result; it is rejected
during semantic analysis before IR/native publication with `Cannot access
member of non-struct type`. Formatter and native LSP positive/negative cases
pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableReduceResultArtifacts.vj` | `test-workflow-source-vm-nullable-reduce-result-artifacts` 12/12 PASS | `test_workflow_nullable_reduce_result_artifacts_native.sh` PASS | `workflowNullableReduceResultArtifactsInvalid.vj` rejected during semantic analysis (`Cannot access member of non-struct type`) | positive + invalid B559 PASS | B559 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B559 closes `1/1` newly selected owner; the M14 denominator remains the
unchanged `695` source owner groups.

## Activity primitive-result expressions batch B560

The Activity primitive-result expression owner has a complete positive and
negative pair. A returning `float` Activity is consumed by arithmetic before
`output`, and a returning `bool` Activity is consumed by boolean evaluation
before `publish`; source-backed VM and generated-native paths preserve the
declared results and sink values. The void-Activity expression is rejected
during semantic analysis before IR/native publication with `Workflow data
statement requires a scalar, static JSON literal, workflow input reference,
or evaluator-compatible expression`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowActivityPrimitiveResultExpressions.vj` | `test-workflow-source-vm-host` 12/12 PASS (primitive result/evaluator sink path) | `test_workflow_activity_primitive_result_expressions_native.sh` PASS | `workflowActivityPrimitiveResultExpressionsInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + invalid B560 PASS | B560 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B560 revalidates and closes `1/1` previously unclosed M14 owner; the
denominator remains the unchanged `695` source owner groups.

## Aggregate equality batch B561

The aggregate equality owner now has a complete VM/native and tooling pair.
The positive source compares structurally equal JSON objects and structurally
different objects through typed equality/inequality evaluators, preserving
member-order-insensitive equality and the expected output booleans on the VM
and generated-native hosts. The scalar equality negative is rejected before
native publication with `Workflow entry 'release' cannot be lowered (error 5
at statement 0)`. A missing native-vjls negative fixture was added and now
passes alongside the positive case; formatter checks pass for all four source
and LSP files.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowAggregateEquality.vj` | `test-workflow-source-vm-host` 12/12 PASS (aggregate equality evaluator path) | `test_workflow_aggregate_equality_native.sh` PASS | `workflowAggregateEqualityInvalid.vj` rejected during code generation (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`) | positive + invalid source/LSP files PASS | B561 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B561 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean AND with Activity batch B562

The boolean conjunction with Activity owner has a complete positive and
negative pair. A declared boolean workflow input is combined with `true`
before being passed through `with` to the Activity; source-backed VM and
generated-native hosts preserve the boolean argument and complete
successfully. The integer operand negative is rejected during semantic
analysis before IR/native publication with `Invalid operand types for binary
operator` and the resulting argument type mismatch. The formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanAndWithActivity.vj` | `test-workflow-source-vm-host` 12/12 PASS (boolean `with` Activity path) | `bash scripts/workflow/tests/data/scalar/boolean_and_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowBooleanAndWithActivityInvalid.vj` rejected during semantic analysis (`Invalid operand types for binary operator`; `Argument 1 type mismatch: expected bool, got error`) | positive + invalid source/LSP files PASS | B562 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B562 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean NOT with Activity batch B563

The boolean negation with Activity owner has a complete positive and negative
pair. A declared boolean workflow input is negated and combined with `true`
before being passed through `with` to the Activity; source-backed VM and
generated-native hosts preserve the boolean argument and complete
successfully. The integer operand negative is rejected during semantic
analysis before IR/native publication with `Invalid operand types for binary
operator` and the resulting argument type mismatch. The formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanNotWithActivity.vj` | `test-workflow-source-vm-host` 12/12 PASS (boolean negation `with` Activity path) | `bash scripts/workflow/tests/data/scalar/boolean_not_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowBooleanNotWithActivityInvalid.vj` rejected during semantic analysis (`Invalid operand types for binary operator`; `Argument 1 type mismatch: expected bool, got error`) | positive + invalid source/LSP files PASS | B563 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B563 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean OR with Activity batch B564

The boolean disjunction with Activity owner has a complete positive and
negative pair. A declared boolean workflow input is combined with `true`
before being passed through `with` to the Activity; source-backed VM and
generated-native hosts preserve the boolean argument and complete
successfully. The integer operand negative is rejected during semantic
analysis before IR/native publication with `Invalid operand types for binary
operator` and the resulting argument type mismatch. The formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanWithActivity.vj` | `test-workflow-source-vm-host` 12/12 PASS (boolean OR `with` Activity path) | `bash scripts/workflow/tests/data/scalar/boolean_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowBooleanWithActivityInvalid.vj` rejected during semantic analysis (`Invalid operand types for binary operator`; `Argument 1 type mismatch: expected bool, got error`) | positive + invalid source/LSP files PASS | B564 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B564 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean helper with Activity batch B565

The boolean helper with Activity owner has a complete positive and negative
pair. A pure `isReady(int) -> bool` evaluator is passed through `with` to the
Activity; source-backed VM and generated-native hosts preserve the boolean
result and complete successfully. The invalid helper call is rejected during
semantic analysis before IR/native publication with `Argument 1 type
mismatch: expected string, got int`. The formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanHelperWithActivity.vj` | `test-workflow-source-vm-boolean-helper-with-activity` 12/12 PASS | `bash scripts/workflow/tests/data/scalar/boolean_helper_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowBooleanHelperWithActivityInvalid.vj` rejected by `bash scripts/workflow/tests/data/scalar/boolean_helper_with_activity_negative.sh $VJ_ARTIFACT_ROOT/bin/vj` (`Argument 1 type mismatch: expected string, got int`) | positive + invalid source/LSP files PASS | B565 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B565 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean helper output batch B566

The boolean helper output owner has a complete positive and shared-negative
pair. A pure `isReady(int) -> bool` evaluator reaches the `output` sink as
`true` on the VM CLI and generated-native host paths. The shared void-Activity
output negative is rejected during semantic analysis before IR/native
publication with `Workflow data statement requires a scalar, static JSON
literal, workflow input reference, or evaluator-compatible expression`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanHelperOutput.vj` | `vj run --workflow release` (`output result=true`) PASS | `bash scripts/workflow/tests/data/scalar/boolean_helper_output.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowActivityResultSinksInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + shared invalid source/LSP files PASS | B566 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B566 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean publish binding batch B567

The boolean publish binding owner has a complete positive and shared-negative
pair. A declared boolean workflow input is resolved by the VM CLI and passed
to the `publish` sink as `true`; the generated-native host preserves the same
input resolution and publish callback. The shared invalid publish expression
is rejected during semantic analysis before IR/native publication with
`Workflow data statement requires a scalar, static JSON literal, workflow
input reference, or evaluator-compatible expression`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanPublishBinding.vj` | `vj run --workflow release --input enabled=true` (`publish published=true`) PASS | `bash scripts/workflow/tests/data/scalar/boolean_publish_binding.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowPublishInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + shared invalid LSP files PASS | B567 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B567 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean output binding batch B568

The boolean output binding owner has a complete positive and shared-negative
pair. A declared boolean workflow input is resolved by the VM CLI and passed
to the `output` sink as `true`; the generated-native host preserves the same
input resolution and output callback. The shared invalid nested input
declaration is rejected during semantic analysis before IR/native publication
with `Workflow input declarations are allowed only in the workflow entry
body`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanOutputBinding.vj` | `vj run --workflow release --input enabled=true` (`output result=true`) PASS | `bash scripts/workflow/tests/data/scalar/boolean_output_binding.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowInputInvalid.vj` rejected during semantic analysis (`Workflow input declarations are allowed only in the workflow entry body`) | positive + shared invalid LSP files PASS | B568 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B568 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean publish literal batch B569

The boolean publish literal owner has a complete positive and shared-negative
pair. A static `true` literal reaches the `publish` sink as `published=true`
on the VM CLI and generated-native host paths. The shared invalid publish
expression is rejected during semantic analysis before IR/native publication
with `Workflow data statement requires a scalar, static JSON literal,
workflow input reference, or evaluator-compatible expression`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanPublishLiteral.vj` | `vj run --workflow release` (`publish published=true`) PASS | `bash scripts/workflow/tests/data/scalar/boolean_publish_literal.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowPublishInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + shared invalid LSP files PASS | B569 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B569 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean artifact literal batch B570

The boolean artifact literal owner has a complete positive and shared-negative
pair. A static `true` literal reaches the `artifact` sink as
`packaged=true` on the VM CLI and generated-native host paths. The shared
invalid sink expression is rejected during semantic analysis before IR/native
publication with `Workflow data statement requires a scalar, static JSON
literal, workflow input reference, or evaluator-compatible expression`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanArtifactLiteral.vj` | `vj run --workflow release` (`artifact packaged=true`) PASS | `bash scripts/workflow/tests/data/scalar/boolean_artifact_literal.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowPublishInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + shared invalid LSP files PASS | B570 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B570 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean artifact binding batch B571

The boolean artifact binding owner has a complete positive and shared-negative
pair. A declared boolean workflow input is resolved by the VM CLI and passed
to the `artifact` sink as `packaged=true`; the generated-native host preserves
the same input resolution and artifact callback. The shared invalid sink
expression is rejected during semantic analysis before IR/native publication
with `Workflow data statement requires a scalar, static JSON literal,
workflow input reference, or evaluator-compatible expression`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanArtifactBinding.vj` | `vj run --workflow release --input enabled=true` (`artifact packaged=true`) PASS | `bash scripts/workflow/tests/data/scalar/boolean_artifact_binding.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowPublishInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + shared invalid LSP files PASS | B571 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B571 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Boolean output literal batch B572

The boolean output literal owner has a complete positive and shared-negative
pair. A static `true` literal reaches the `output` sink as `result=true` on
the VM CLI and generated-native host paths. The shared invalid output
expression is rejected during semantic analysis before IR/native publication
with `Workflow data statement requires a scalar, static JSON literal,
workflow input reference, or evaluator-compatible expression`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowBooleanOutputLiteral.vj` | `vj run --workflow release` (`output result=true`) PASS | `bash scripts/workflow/tests/data/scalar/boolean_output_literal.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowOutputInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + shared invalid LSP files PASS | B572 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B572 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## String output literal batch B573

The string output literal owner has a complete positive and negative pair. A
static `"ready"` literal reaches the `output` sink as `result=ready` on the
VM CLI and generated-native host paths. The invalid void-Activity expression
is rejected during semantic analysis before IR/native publication with
`Workflow data statement requires a scalar, static JSON literal, workflow
input reference, or evaluator-compatible expression`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringOutputLiteral.vj` | `vj run --workflow release` (`output result=ready`) PASS | `bash scripts/workflow/tests/data/scalar/string_output_literal.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowStringOutputLiteralInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + invalid source/LSP files PASS | B573 positive + invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B573 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## String output binding batch B574

The string output binding owner has a complete positive and shared-negative
pair. A declared string workflow input is resolved by the VM CLI and passed to
the `output` sink as `result=ready`; the generated-native host preserves the
same input resolution and output callback. The shared invalid nested input
declaration is rejected during semantic analysis before IR/native publication
with `Workflow input declarations are allowed only in the workflow entry
body`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringOutputBinding.vj` | `vj run --workflow release --input message=ready` (`output result=ready`) PASS | `bash scripts/workflow/tests/data/scalar/string_output_binding.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowInputInvalid.vj` rejected during semantic analysis (`Workflow input declarations are allowed only in the workflow entry body`) | positive + shared invalid LSP files PASS | B574 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B574 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## String publish literal batch B575

The string publish literal owner has a complete positive and shared-negative
pair. A static `"ready"` literal reaches the `publish` sink as
`published=ready` on the source-backed VM and generated-native host paths. The
shared invalid publish expression is rejected during semantic analysis before
IR/native publication with `Workflow data statement requires a scalar, static
JSON literal, workflow input reference, or evaluator-compatible expression`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringPublishLiteral.vj` | `test-workflow-source-vm-string-publish-literal` 12/12 PASS; `vj run` (`publish published=ready`) PASS | `bash scripts/workflow/tests/data/scalar/string_publish_literal.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowPublishInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + shared invalid LSP files PASS | B575 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B575 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## String publish binding batch B576

The string publish binding owner has a complete positive and shared-negative
pair. A declared string workflow input is resolved by the source-backed VM and
VM CLI, then passed to the `publish` sink as `published=ready`; the generated-
native host preserves the same input resolution and publish callback. The
shared invalid nested input declaration is rejected during semantic analysis
before IR/native publication with `Workflow input declarations are allowed
only in the workflow entry body`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringPublishBinding.vj` | `test-workflow-source-vm-string-publish-binding` 12/12 PASS; `vj run --input message=ready` (`publish published=ready`) PASS | `bash scripts/workflow/tests/data/scalar/string_publish_binding.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowInputInvalid.vj` rejected during semantic analysis (`Workflow input declarations are allowed only in the workflow entry body`) | positive + shared invalid LSP files PASS | B576 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B576 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## String pure-evaluator publish batch B577

The string pure-evaluator publish owner has a complete positive and
shared-negative pair. Imported generic `identity<string>("hello")` reaches the
`publish` sink as `textPublished=hello` on the source-backed VM and
generated-native paths, including module folding. The shared invalid sink
expression is rejected during semantic analysis before IR/native publication
with `Workflow data statement requires a scalar, static JSON literal,
workflow input reference, or evaluator-compatible expression`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowStringPureEvaluatorPublish.vj` | `test-workflow-source-vm-string-pure-evaluator-publish` 12/12 PASS; `vj run` (`publish textPublished=hello`) PASS | `bash scripts/workflow/tests/data/scalar/string_pure_evaluator_publish.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS (one imported module folded) | shared `workflowActivityResultSinksInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`) | positive + shared invalid LSP files PASS | B577 positive + shared invalid: 2 cases passed |

The focused evidence-index and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B577 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Float output literal batch B578

The float output literal owner has a complete positive and shared-negative
pair. The source-backed VM reaches `output result=2.5`, and the generated
native host receives the same `VJ_WORKFLOW_ARGUMENT_FLOAT` value. The shared
invalid output expression is rejected during semantic analysis before native
emission with the owning workflow data-statement diagnostic. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatOutputLiteral.vj` | `vj run --workflow release` (`output result=2.5`) PASS | `bash scripts/workflow/tests/data/scalar/float_output_literal.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS (`VJ_WORKFLOW_ARGUMENT_FLOAT(2.5)`) | shared `workflowOutputInvalid.vj` rejected during semantic analysis (`Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression`); nonzero exit confirmed | positive + shared invalid LSP files PASS | B578 positive + shared invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B578 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Float output binding batch B579

The float output binding owner has a complete positive and negative pair. A
workflow input value of `2.5` reaches `output result` identically on the
source-backed VM and generated native host. The invalid float division
expression is rejected during semantic analysis before native emission with
`Invalid operand types for binary operator`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatOutputBinding.vj` | `vj run --workflow release --input ratio=2.5` (`output result=2.5`) PASS | `bash scripts/workflow/tests/data/scalar/float_output_binding.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowFloatDivisionOutputInvalid.vj` rejected during semantic analysis (`Invalid operand types for binary operator`); nonzero exit confirmed | positive + invalid files PASS | B579 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B579 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Float addition output batch B580

The float addition output owner has a complete positive and shared-negative
pair. A named-schema member value of `2.5` plus the static literal `1.5`
reaches `output result=4` on the source-backed VM and generated native host.
The shared invalid float binary expression is rejected during semantic
analysis before native emission with `Invalid operand types for binary
operator`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatAdditionOutput.vj` | `vj run --workflow release` (`output result=4`) PASS | `bash scripts/workflow/tests/data/scalar/float_addition_output.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | shared `workflowFloatDivisionOutputInvalid.vj` rejected during semantic analysis (`Invalid operand types for binary operator`); nonzero exit confirmed | positive + invalid files PASS | B580 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B580 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Float add-with-Activity batch B581

The float add-with-Activity owner has a complete positive and shared-negative
pair. The local Activity receives `ratio + 1.5` as `4` on the source-backed VM
and the equivalent external Activity declaration passes the generated native
host gate. The invalid float input boundary is rejected during semantic
analysis before native emission with `Argument 1 type mismatch: expected
float, got string`. Formatter and native LSP positive/negative cases pass.
This owner has no dedicated build-graph VM step, so the VM evidence is the
direct source-backed `vj run` result rather than a claimed `12/12` target.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatAddWithActivity.vj` | `vj run --workflow release --input ratio=2.5` (`workflow-float-add-with=4`) PASS | `bash scripts/workflow/tests/data/scalar/float_add_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` (external declaration) PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B581 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B581 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Float subtract-with-Activity batch B582

The float subtract-with-Activity owner has a complete positive and shared-
negative pair. The local Activity receives `ratio - 0.5` as `2` on the
source-backed VM and the equivalent external Activity declaration passes the
generated native host gate. The invalid float input boundary is rejected
during semantic analysis before native emission with `Argument 1 type
mismatch: expected float, got string`. Formatter and native LSP
positive/negative cases pass. This owner has no dedicated build-graph VM
step, so the VM evidence is the direct source-backed `vj run` result rather
than a claimed `12/12` target.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatSubtractWithActivity.vj` | `vj run --workflow release --input ratio=2.5` (`workflow-float-subtract-with=2`) PASS | `bash scripts/workflow/tests/data/scalar/float_subtract_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` (external declaration) PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B582 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B582 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Float divide-with-Activity batch B583

The float divide-with-Activity owner has a complete positive and shared-
negative pair. The local Activity receives `ratio / 2.0` as `1.25` on the
source-backed VM and the equivalent external Activity declaration passes the
generated native host gate. The invalid float input boundary is rejected
during semantic analysis before native emission with `Argument 1 type
mismatch: expected float, got string`. Formatter and native LSP
positive/negative cases pass. This owner has no dedicated build-graph VM
step, so the VM evidence is the direct source-backed `vj run` result rather
than a claimed `12/12` target.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatDivideWithActivity.vj` | `vj run --workflow release --input ratio=2.5` (`workflow-float-divide-with=1.25`) PASS | `bash scripts/workflow/tests/data/scalar/float_divide_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` (external declaration) PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B583 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B583 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Float multiply-with-Activity batch B584

The float multiply-with-Activity owner has a complete positive and shared-
negative pair. The local Activity receives `ratio * 2.0` as `5` on the
source-backed VM and the equivalent external Activity declaration passes the
generated native host gate. The invalid float input boundary is rejected
during semantic analysis before native emission with `Argument 1 type
mismatch: expected float, got string`. Formatter and native LSP
positive/negative cases pass. This owner has no dedicated build-graph VM
step, so the VM evidence is the direct source-backed `vj run` result rather
than a claimed `12/12` target.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatMultiplyWithActivity.vj` | `vj run --workflow release --input ratio=2.5` (`workflow-float-multiply-with=5`) PASS | `bash scripts/workflow/tests/data/scalar/float_multiply_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` (external declaration) PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B584 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B584 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Float modulo-with-Activity batch B585

The float modulo-with-Activity owner has a complete positive and shared-
negative pair. The local Activity receives `ratio % 2.0` as `1.5` on the
source-backed VM and the equivalent external Activity declaration passes the
generated native host gate. The invalid float input boundary is rejected
during semantic analysis before native emission with `Argument 1 type
mismatch: expected float, got string`. Formatter and native LSP
positive/negative cases pass. This owner has no dedicated build-graph VM
step, so the VM evidence is the direct source-backed `vj run` result rather
than a claimed `12/12` target.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowFloatModuloWithActivity.vj` | `vj run --workflow release --input ratio=5.5` (`workflow-float-modulo-with=1.5`) PASS | `bash scripts/workflow/tests/data/scalar/float_modulo_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` (external declaration) PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B585 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B585 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic nullable generic result batch B586

The dynamic nullable generic-result owner has a complete positive and
negative pair. A dynamic index into `IndexedEnvelope<int>` containing
nullable elements reaches `output selected=41` on both the source-backed VM
and generated native host. The invalid aggregate element type is rejected
during semantic analysis before native emission with `Array element type
mismatch: expected int?, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicNullableGenericResult.vj` | `vj run --workflow release --input position=0` (`output selected=41`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_nullable_generic_result.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowDynamicNullableGenericResultInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected int?, got string`); nonzero exit confirmed | positive + invalid files PASS | B586 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B586 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate equality artifact batch B587

The dynamic aggregate equality artifact owner has a complete positive and
negative pair. Two dynamically selected aggregate members compare equal and
reach `artifact equal=true` on both the source-backed VM and generated native
host. The invalid dynamic aggregate arithmetic boundary is rejected during
native lowering before object emission with `Workflow entry 'release' cannot
be lowered (error 5 at statement 2)`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityArtifact.vj` | `vj run --workflow release --input position=0 --input field=customer` (`artifact equal=true`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_equality_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B587 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B587 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate equality output batch B588

The dynamic aggregate equality output owner has a complete positive and
negative pair. Two dynamically selected aggregate members compare equal and
reach `output equal=true` on both the source-backed VM and generated native
host. The invalid dynamic aggregate arithmetic boundary is rejected during
native lowering before object emission with `Workflow entry 'release' cannot
be lowered (error 5 at statement 2)`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityOutput.vj` | `vj run --workflow release --input position=0 --input field=customer` (`output equal=true`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_equality_output.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B588 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B588 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate equality publish batch B589

The dynamic aggregate equality publish owner has a complete positive and
negative pair. Two dynamically selected aggregate members compare equal and
reach `publish equal=true` on both the source-backed VM and generated native
host. The invalid dynamic aggregate arithmetic boundary is rejected during
native lowering before object emission with `Workflow entry 'release' cannot
be lowered (error 5 at statement 2)`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityPublish.vj` | `vj run --workflow release --input position=0 --input field=customer` (`publish equal=true`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_equality_publish.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B589 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B589 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate equality with-Activity batch B590

The dynamic aggregate equality with-Activity owner has a complete positive
and negative pair. Two dynamically selected aggregate members compare equal,
and the local Activity receives `true` on the source-backed VM; the equivalent
external Activity declaration passes the generated native host gate. The
invalid dynamic aggregate arithmetic boundary is rejected during native
lowering before object emission with `Workflow entry 'release' cannot be
lowered (error 5 at statement 2)`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityWithActivity.vj` | local source pair `workflowDynamicAggregateEqualityWithActivityLocal.vj`; `vj run --workflow release --input position=0 --input field=customer` (`workflow-with-equal=true`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_equality_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` (external declaration) PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive external + local + invalid files PASS | B590 external positive + local positive + invalid: 3 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B590 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate ternary artifact batch B591

The dynamic aggregate ternary artifact owner has a complete positive and
negative pair. With `enabled=true`, the selected dynamic aggregate reaches
`artifact selected={"value":41}` on both the source-backed VM and generated
native host. The invalid dynamic aggregate arithmetic boundary is rejected
during native lowering before object emission with `Workflow entry 'release'
cannot be lowered (error 5 at statement 2)`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryArtifact.vj` | `vj run --workflow release --input enabled=true --input position=0 --input field=customer` (`artifact selected={"value":41}`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_ternary_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B591 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B591 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate ternary output batch B592

The dynamic aggregate ternary output owner has a complete positive and
negative pair. With `enabled=true`, the selected dynamic aggregate reaches
`output selected={"value":41}` on both the source-backed VM and generated
native host. The invalid dynamic aggregate arithmetic boundary is rejected
during native lowering before object emission with `Workflow entry 'release'
cannot be lowered (error 5 at statement 2)`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryOutput.vj` | `vj run --workflow release --input enabled=true --input position=0 --input field=customer` (`output selected={"value":41}`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_ternary_output.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B592 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B592 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate ternary publish batch B593

The dynamic aggregate ternary publish owner has a complete positive and
negative pair. With `enabled=true`, the selected dynamic aggregate reaches
`publish selected={"value":41}` on both the source-backed VM and generated
native host. The invalid dynamic aggregate arithmetic boundary is rejected
during native lowering before object emission with `Workflow entry 'release'
cannot be lowered (error 5 at statement 2)`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryPublish.vj` | `vj run --workflow release --input enabled=true --input position=0 --input field=customer` (`publish selected={"value":41}`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_ternary_publish.sh $VJ_ARTIFACT_ROOT/bin/vj` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B593 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B593 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate ternary with-Activity batch B594

The dynamic aggregate ternary with-Activity owner has a complete positive and
negative pair. With `enabled=true`, the local Activity receives the selected
aggregate `{"value":41}` on the source-backed VM; the equivalent external
Activity declaration passes the generated native host gate. The invalid
dynamic aggregate arithmetic boundary is rejected during native lowering
before object emission with `Workflow entry 'release' cannot be lowered
(error 5 at statement 2)`. Formatter and native LSP positive/negative cases
pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryWithActivity.vj` | local source pair `workflowDynamicAggregateTernaryWithActivityLocal.vj`; `vj run --workflow release --input enabled=true --input position=0 --input field=customer` (`workflow-with={"value":41}`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_ternary_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj` (external declaration) PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive external + local + invalid files PASS | B594 external positive + local positive + invalid: 3 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B594 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate inequality artifact batch B595

The dynamic aggregate inequality artifact owner has a complete positive and
negative pair. Two dynamically selected aggregate members compare different
and reach `artifact different=true` on the source-backed VM. The existing
dynamic aggregate equality artifact harness, invoked in its explicit
`inequality` mode, passes the generated native host path. The invalid dynamic
aggregate arithmetic boundary is rejected during native lowering before
object emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 2)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityArtifact.vj` | `vj run --workflow release --input position=0 --input field=customer` (`artifact different=true`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_equality_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowDynamicAggregateInequalityArtifact.vj inequality` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B595 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B595 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate inequality output batch B596

The dynamic aggregate inequality output owner has a complete positive and
negative pair. Two dynamically selected aggregate members compare different
and reach `output different=true` on the source-backed VM. The existing
dynamic aggregate equality output harness, invoked in its explicit
`inequality` mode, passes the generated native host path. The invalid dynamic
aggregate arithmetic boundary is rejected during native lowering before
object emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 2)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityOutput.vj` | `vj run --workflow release --input position=0 --input field=customer` (`output different=true`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_equality_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflowDynamicAggregateInequalityOutput.vj inequality` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B596 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B596 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate inequality publish batch B597

The dynamic aggregate inequality publish owner has a complete positive and
negative pair. Two dynamically selected aggregate members compare different
and reach `publish different=true` on the source-backed VM. The existing
dynamic aggregate equality publish harness, invoked in its explicit
`inequality` mode, passes the generated native host path. The invalid dynamic
aggregate arithmetic boundary is rejected during native lowering before
object emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 2)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityPublish.vj` | `vj run --workflow release --input position=0 --input field=customer` (`publish different=true`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_equality_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowDynamicAggregateInequalityPublish.vj inequality` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive + invalid files PASS | B597 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B597 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic aggregate inequality with-Activity batch B598

The dynamic aggregate inequality with-Activity owner has a complete positive
and negative pair. The local Activity receives `true` for the unequal dynamic
aggregate values on the source-backed VM; the existing external Activity
native harness, invoked in its explicit `inequality` mode, also passes. The
invalid dynamic aggregate arithmetic boundary is rejected during native
lowering before object emission with `Workflow entry 'release' cannot be
lowered (error 5 at statement 2)`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityWithActivity.vj` | local source pair `workflowDynamicAggregateInequalityWithActivityLocal.vj`; `vj run --workflow release --input position=0 --input field=customer` (`workflow-with-not-equal=true`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_aggregate_equality_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowDynamicAggregateInequalityWithActivity.vj inequality` PASS | `workflowDynamicAggregateArithmeticInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 2)`); nonzero exit confirmed | positive external + local + invalid files PASS | B598 external positive + local positive + invalid: 3 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B598 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer addition artifact batch B599

The integer addition artifact owner has a complete positive and negative pair.
The named-schema member value `41` plus the literal `1` reaches
`artifact packaged=42` on the source-backed VM and generated native host. The
invalid artifact expression is rejected during native lowering before object
emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 0)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerAdditionArtifact.vj` | `vj run --workflow release` (`artifact packaged=42`) PASS | `bash scripts/workflow/tests/data/scalar/integer_addition_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerAdditionArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B599 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B599 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer addition output batch B600

The integer addition output owner has a complete positive and negative pair.
The named-schema member value `41` plus the literal `1` reaches
`output result=42` on the source-backed VM and generated native host. The
invalid output expression is rejected during native lowering before object
emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 0)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerAdditionOutput.vj` | `vj run --workflow release` (`output result=42`) PASS | `bash scripts/workflow/tests/data/scalar/integer_addition_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerAdditionOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B600 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B600 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer addition publish batch B601

The integer addition publish owner has a complete positive and negative pair.
The named-schema member value `41` plus the literal `1` reaches
`publish published=42` on the source-backed VM and generated native host. The
invalid publish expression is rejected during native lowering before object
emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 0)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerAdditionPublish.vj` | `vj run --workflow release` (`publish published=42`) PASS | `bash scripts/workflow/tests/data/scalar/integer_addition_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerAdditionPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B601 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B601 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer division artifact batch B602

The integer division artifact owner has a complete positive and negative pair.
The named-schema member value `42` divided by `6` reaches `artifact
packaged=7` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerDivisionArtifact.vj` | `vj run --workflow release` (`artifact packaged=7`) PASS | `bash scripts/workflow/tests/data/scalar/integer_division_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerDivisionArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B602 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B602 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer division output batch B603

The integer division output owner has a complete positive and negative pair.
The named-schema member value `42` divided by `6` reaches `output result=7` on
the source-backed VM and generated native host. The invalid output expression
is rejected during native lowering before object emission with `Workflow entry
'release' cannot be lowered (error 5 at statement 0)`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerDivisionOutput.vj` | `vj run --workflow release` (`output result=7`) PASS | `bash scripts/workflow/tests/data/scalar/integer_division_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerDivisionOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B603 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B603 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer division publish batch B604

The integer division publish owner has a complete positive and negative pair.
The named-schema member value `42` divided by `6` reaches `publish
published=7` on the source-backed VM and generated native host. The invalid
publish expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerDivisionPublish.vj` | `vj run --workflow release` (`publish published=7`) PASS | `bash scripts/workflow/tests/data/scalar/integer_division_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerDivisionPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B604 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B604 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer multiplication artifact batch B605

The integer multiplication artifact owner has a complete positive and
negative pair. The named-schema member value `7` multiplied by `6` reaches
`artifact packaged=42` on the source-backed VM and generated native host. The
invalid artifact expression is rejected during native lowering before object
emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 0)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerMultiplicationArtifact.vj` | `vj run --workflow release` (`artifact packaged=42`) PASS | `bash scripts/workflow/tests/data/scalar/integer_multiplication_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerMultiplicationArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B605 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B605 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer multiplication output batch B606

The integer multiplication output owner has a complete positive and negative
pair. The named-schema member value `7` multiplied by `6` reaches
`output result=42` on the source-backed VM and generated native host. The
invalid artifact expression is rejected during native lowering before object
emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 0)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerMultiplicationOutput.vj` | `vj run --workflow release` (`output result=42`) PASS | `bash scripts/workflow/tests/data/scalar/integer_multiplication_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerMultiplicationOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B606 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B606 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer multiplication publish batch B607

The integer multiplication publish owner has a complete positive and negative
pair. The named-schema member value `7` multiplied by `6` reaches
`publish published=42` on the source-backed VM and generated native host. The
invalid artifact expression is rejected during native lowering before object
emission with `Workflow entry 'release' cannot be lowered (error 5 at
statement 0)`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerMultiplicationPublish.vj` | `vj run --workflow release` (`publish published=42`) PASS | `bash scripts/workflow/tests/data/scalar/integer_multiplication_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerMultiplicationPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B607 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B607 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer modulo artifact batch B608

The integer modulo artifact owner has a complete positive and negative pair.
The named-schema member value `42` modulo `5` reaches `artifact packaged=2`
on the source-backed VM and generated native host. The invalid artifact
expression is rejected during native lowering before object emission with
`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerModuloArtifact.vj` | `vj run --workflow release` (`artifact packaged=2`) PASS | `bash scripts/workflow/tests/data/scalar/integer_modulo_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerModuloArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B608 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B608 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer modulo output batch B609

The integer modulo output owner has a complete positive and negative pair. The
named-schema member value `42` modulo `5` reaches `output result=2` on the
source-backed VM and generated native host. The invalid artifact expression is
rejected during native lowering before object emission with `Workflow entry
'release' cannot be lowered (error 5 at statement 0)`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerModuloOutput.vj` | `vj run --workflow release` (`output result=2`) PASS | `bash scripts/workflow/tests/data/scalar/integer_modulo_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerModuloOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B609 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B609 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer modulo publish batch B610

The integer modulo publish owner has a complete positive and negative pair. The
named-schema member value `42` modulo `5` reaches `publish published=2` on the
source-backed VM and generated native host. The invalid artifact expression is
rejected during native lowering before object emission with `Workflow entry
'release' cannot be lowered (error 5 at statement 0)`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerModuloPublish.vj` | `vj run --workflow release` (`publish published=2`) PASS | `bash scripts/workflow/tests/data/scalar/integer_modulo_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerModuloPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B610 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B610 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer modulo with Activity batch B611

The integer modulo with Activity owner has a complete positive and negative
pair. With host input `orderId=42`, the source-backed VM and generated native
host pass `orderId % 5` as the Activity argument and reach
`workflow-integer-modulo-with=2`. The invalid string Activity argument is
rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerModuloWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-integer-modulo-with=2`) PASS | `bash scripts/workflow/tests/data/scalar/integer_modulo_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerModuloWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B611 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B611 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer subtraction artifact batch B612

The integer subtraction artifact owner has a complete positive and negative
pair. The named-schema member value `41` minus `1` reaches `artifact
packaged=40` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerSubtractionArtifact.vj` | `vj run --workflow release` (`artifact packaged=40`) PASS | `bash scripts/workflow/tests/data/scalar/integer_subtraction_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerSubtractionArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B612 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B612 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer subtraction output batch B613

The integer subtraction output owner has a complete positive and negative pair.
The named-schema member value `41` minus `1` reaches `output result=40` on the
source-backed VM and generated native host. The invalid artifact expression is
rejected during native lowering before object emission with `Workflow entry
'release' cannot be lowered (error 5 at statement 0)`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerSubtractionOutput.vj` | `vj run --workflow release` (`output result=40`) PASS | `bash scripts/workflow/tests/data/scalar/integer_subtraction_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerSubtractionOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B613 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B613 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer subtraction publish batch B614

The integer subtraction publish owner has a complete positive and negative
pair. The named-schema member value `41` minus `1` reaches `publish
published=40` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerSubtractionPublish.vj` | `vj run --workflow release` (`publish published=40`) PASS | `bash scripts/workflow/tests/data/scalar/integer_subtraction_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerSubtractionPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B614 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B614 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer subtraction with Activity batch B615

The integer subtraction with Activity owner has a complete positive and
negative pair. With host input `orderId=42`, the source-backed VM and generated
native host pass `orderId - 1` as the Activity argument and reach
`workflow-integer-subtract-with=41`. The invalid string Activity argument is
rejected during semantic analysis before object emission with `Argument 1 type
mismatch: expected int, got string`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerSubtractWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-integer-subtract-with=41`) PASS | `bash scripts/workflow/tests/data/scalar/integer_subtract_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerSubtractWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B615 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B615 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer greater-than artifact batch B616

The integer greater-than artifact owner has a complete positive and negative
pair. The named-schema member value `42` compared with `41` reaches `artifact
packaged=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerGreaterThanArtifact.vj` | `vj run --workflow release` (`artifact packaged=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_greater_than_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerGreaterThanArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B616 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B616 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer greater-than output batch B617

The integer greater-than output owner has a complete positive and negative pair.
The named-schema member value `5` compared with `3` reaches `output result=true`
on the source-backed VM and generated native host. The invalid artifact
expression is rejected during native lowering before object emission with
`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerGreaterThanOutput.vj` | `vj run --workflow release` (`output result=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_greater_than_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerGreaterThanOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B617 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B617 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer greater-than publish batch B618

The integer greater-than publish owner has a complete positive and negative
pair. The named-schema member value `42` compared with `41` reaches `publish
published=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerGreaterThanPublish.vj` | `vj run --workflow release` (`publish published=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_greater_than_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerGreaterThanPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B618 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B618 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer greater-than with Activity batch B619

The integer greater-than with Activity owner has a complete positive and
negative pair. The named-schema member value `5` compared with `3` is passed as
a boolean Activity argument, and the source-backed VM and generated native host
reach `workflow-integer-greater-than=true`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerGreaterThanWithActivity.vj` | `vj run --workflow release` (`workflow-integer-greater-than=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_greater_than_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerGreaterThanWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B619 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B619 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer greater-equal artifact batch B620

The integer greater-equal artifact owner has a complete positive and negative
pair. The named-schema member value `42` compared with `42` reaches `artifact
packaged=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerGreaterEqualArtifact.vj` | `vj run --workflow release` (`artifact packaged=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_greater_equal_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerGreaterEqualArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B620 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B620 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer greater-equal output batch B621

The integer greater-equal output owner has a complete positive and negative
pair. The named-schema member value `3` compared with `3` reaches `output
result=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerGreaterEqualOutput.vj` | `vj run --workflow release` (`output result=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_greater_equal_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerGreaterEqualOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B621 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B621 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer greater-equal publish batch B622

The integer greater-equal publish owner has a complete positive and negative
pair. The named-schema member value `42` compared with `42` reaches `publish
published=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerGreaterEqualPublish.vj` | `vj run --workflow release` (`publish published=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_greater_equal_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerGreaterEqualPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B622 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B622 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer greater-equal with Activity batch B623

The integer greater-equal with Activity owner has a complete positive and
negative pair. The named-schema member value `3` compared with `3` is passed as
a boolean Activity argument, and the source-backed VM and generated native host
reach `workflow-integer-greater-equal=true`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerGreaterEqualWithActivity.vj` | `vj run --workflow release` (`workflow-integer-greater-equal=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_greater_equal_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerGreaterEqualWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B623 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B623 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer less-than artifact batch B624

The integer less-than artifact owner has a complete positive and negative pair.
The named-schema member value `41` compared with `42` reaches `artifact
packaged=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerLessThanArtifact.vj` | `vj run --workflow release` (`artifact packaged=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_less_than_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerLessThanArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B624 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B624 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer less-than output batch B625

The integer less-than output owner has a complete positive and negative pair.
The named-schema member value `3` compared with `5` reaches `output result=true`
on the source-backed VM and generated native host. The invalid artifact
expression is rejected during native lowering before object emission with
`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerLessThanOutput.vj` | `vj run --workflow release` (`output result=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_less_than_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerLessThanOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B625 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B625 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer less-than publish batch B626

The integer less-than publish owner has a complete positive and negative pair.
The named-schema member value `41` compared with `42` reaches `publish
published=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerLessThanPublish.vj` | `vj run --workflow release` (`publish published=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_less_than_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerLessThanPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B626 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B626 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer less-than with Activity batch B627

The integer less-than with Activity owner has a complete positive and negative
pair. The named-schema member value `3` compared with `5` is passed as a
boolean Activity argument, and the source-backed VM and generated native host
reach `workflow-integer-less-than=true`. The invalid string Activity argument
is rejected during semantic analysis before object emission with `Argument 1
type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerLessThanWithActivity.vj` | `vj run --workflow release` (`workflow-integer-less-than=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_less_than_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerLessThanWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B627 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B627 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer less-equal artifact batch B628

The integer less-equal artifact owner has a complete positive and negative
pair. The named-schema member value `41` compared with `41` reaches `artifact
packaged=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerLessEqualArtifact.vj` | `vj run --workflow release` (`artifact packaged=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_less_equal_artifact.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerLessEqualArtifactExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B628 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B628 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer less-equal output batch B629

The integer less-equal output owner has a complete positive and negative pair.
The named-schema member value `3` compared with `3` reaches `output result=true`
on the source-backed VM and generated native host. The invalid artifact
expression is rejected during native lowering before object emission with
`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerLessEqualOutput.vj` | `vj run --workflow release` (`output result=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_less_equal_output.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerLessEqualOutputExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B629 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B629 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer less-equal publish batch B630

The integer less-equal publish owner has a complete positive and negative pair.
The named-schema member value `41` compared with `41` reaches `publish
published=true` on the source-backed VM and generated native host. The invalid
artifact expression is rejected during native lowering before object emission
with `Workflow entry 'release' cannot be lowered (error 5 at statement 0)`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerLessEqualPublish.vj` | `vj run --workflow release` (`publish published=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_less_equal_publish.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerLessEqualPublishExternal.vj` PASS | `workflowIntegerArtifactLiteralInvalid.vj` rejected during native lowering (`Workflow entry 'release' cannot be lowered (error 5 at statement 0)`); nonzero exit confirmed | positive + invalid files PASS | B630 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B630 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer less-equal with Activity batch B631

The integer less-equal with Activity owner has a complete positive and negative
pair. The named-schema member value `3` compared with `3` is passed as a
boolean Activity argument, and the source-backed VM and generated native host
reach `workflow-integer-less-equal=true`. The invalid string Activity argument
is rejected during semantic analysis before object emission with `Argument 1
type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerLessEqualWithActivity.vj` | `vj run --workflow release` (`workflow-integer-less-equal=true`) PASS | `bash scripts/workflow/tests/data/scalar/integer_less_equal_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerLessEqualWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B631 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B631 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer addition with Activity batch B632

The integer addition with Activity owner has a complete positive and negative
pair. With host input `orderId=42`, the source-backed VM and generated native
host pass `orderId + 1` as the Activity argument and reach
`workflow-integer-add-with=43`. The invalid string Activity argument is
rejected during semantic analysis before object emission with `Argument 1 type
mismatch: expected int, got string`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerAddWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-integer-add-with=43`) PASS | `bash scripts/workflow/tests/data/scalar/integer_add_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerAddWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B632 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B632 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer division with Activity batch B633

The integer division with Activity owner has a complete positive and negative
pair. With host input `orderId=42`, the source-backed VM and generated native
host pass `orderId / 2` as the Activity argument and reach
`workflow-integer-divide-with=21`. The invalid string Activity argument is
rejected during semantic analysis before object emission with `Argument 1 type
mismatch: expected int, got string`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerDivideWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-integer-divide-with=21`) PASS | `bash scripts/workflow/tests/data/scalar/integer_divide_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerDivideWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B633 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B633 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Integer multiplication with Activity batch B634

The integer multiplication with Activity owner has a complete positive and
negative pair. With host input `orderId=42`, the source-backed VM and generated
native host pass `orderId * 2` as the Activity argument and reach
`workflow-integer-multiply-with=84`. The invalid string Activity argument is
rejected during semantic analysis before object emission with `Argument 1 type
mismatch: expected int, got string`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowIntegerMultiplyWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-integer-multiply-with=84`) PASS | `bash scripts/workflow/tests/data/scalar/integer_multiply_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowIntegerMultiplyWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B634 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B634 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Mixed int-float addition with Activity batch B635

The mixed int-float addition with Activity owner has a complete positive and
negative pair. With host input `orderId=42`, the source-backed VM and generated
native host promote the integer operand, pass `orderId + 1.5` as the float
Activity argument, and reach `workflow-mixed-add-with=43.5`. The invalid string
Activity argument is rejected during semantic analysis before object emission
with `Argument 1 type mismatch: expected float, got string`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMixedAddWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-mixed-add-with=43.5`) PASS | `bash scripts/workflow/tests/data/scalar/mixed_add_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMixedAddWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B635 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B635 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Mixed int-float division with Activity batch B636

The mixed int-float division with Activity owner has a complete positive and
negative pair. With host input `orderId=42`, the source-backed VM and generated
native host promote the integer operand, pass `orderId / 1.5` as the float
Activity argument, and reach `workflow-mixed-divide-with=28`. The invalid
string Activity argument is rejected during semantic analysis before object
emission with `Argument 1 type mismatch: expected float, got string`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMixedDivideWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-mixed-divide-with=28`) PASS | `bash scripts/workflow/tests/data/scalar/mixed_divide_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMixedDivideWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B636 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B636 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Mixed int-float modulo with Activity batch B637

The mixed int-float modulo with Activity owner has a complete positive and
negative pair. With host input `orderId=42`, the source-backed VM and generated
native host promote the integer operand, pass `orderId % 1.5` as the float
Activity argument, and reach `workflow-mixed-modulo-with=0`. The invalid string
Activity argument is rejected during semantic analysis before object emission
with `Argument 1 type mismatch: expected float, got string`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMixedModuloWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-mixed-modulo-with=0`) PASS | `bash scripts/workflow/tests/data/scalar/mixed_modulo_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMixedModuloWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B637 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B637 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Mixed int-float multiplication with Activity batch B638

The mixed int-float multiplication with Activity owner has a complete positive
and negative pair. With host input `orderId=42`, the source-backed VM and
generated native host promote the integer operand, pass `orderId * 1.5` as the
float Activity argument, and reach `workflow-mixed-multiply-with=63`. The
invalid string Activity argument is rejected during semantic analysis before
object emission with `Argument 1 type mismatch: expected float, got string`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMixedMultiplyWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-mixed-multiply-with=63`) PASS | `bash scripts/workflow/tests/data/scalar/mixed_multiply_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMixedMultiplyWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B638 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B638 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Mixed int-float subtraction with Activity batch B639

The mixed int-float subtraction with Activity owner has a complete positive and
negative pair. With host input `orderId=42`, the source-backed VM and generated
native host promote the integer operand, pass `orderId - 1.5` as the float
Activity argument, and reach `workflow-mixed-subtract-with=40.5`. The invalid
string Activity argument is rejected during semantic analysis before object
emission with `Argument 1 type mismatch: expected float, got string`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMixedSubtractWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-mixed-subtract-with=40.5`) PASS | `bash scripts/workflow/tests/data/scalar/mixed_subtract_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMixedSubtractWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B639 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B639 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Reverse mixed float-int addition with Activity batch B640

The reverse mixed float-int addition with Activity owner has a complete
positive and negative pair. With host input `ratio=42.5`, the source-backed VM
and generated native host promote the integer operand, pass `ratio + 2` as the
float Activity argument, and reach `workflow-reverse-mixed-add-with=44.5`. The
invalid string Activity argument is rejected during semantic analysis before
object emission with `Argument 1 type mismatch: expected float, got string`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowReverseMixedAddWithActivity.vj` | `vj run --workflow release --input ratio=42.5` (`workflow-reverse-mixed-add-with=44.5`) PASS | `bash scripts/workflow/tests/data/scalar/reverse_mixed_add_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowReverseMixedAddWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B640 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B640 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Reverse mixed float-int division with Activity batch B641

The reverse mixed float-int division with Activity owner has a complete
positive and negative pair. With host input `ratio=42.5`, the source-backed VM
and generated native host promote the integer operand, pass `ratio / 2` as the
float Activity argument, and reach `workflow-reverse-mixed-divide-with=21.25`.
The invalid string Activity argument is rejected during semantic analysis
before object emission with `Argument 1 type mismatch: expected float, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowReverseMixedDivideWithActivity.vj` | `vj run --workflow release --input ratio=42.5` (`workflow-reverse-mixed-divide-with=21.25`) PASS | `bash scripts/workflow/tests/data/scalar/reverse_mixed_divide_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowReverseMixedDivideWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B641 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B641 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Reverse mixed float-int modulo with Activity batch B642

The reverse mixed float-int modulo with Activity owner has a complete positive
and negative pair. With host input `ratio=42.5`, the source-backed VM and
generated native host promote the integer operand, pass `ratio % 2` as the
float Activity argument, and reach `workflow-reverse-mixed-modulo-with=0.5`.
The invalid string Activity argument is rejected during semantic analysis
before object emission with `Argument 1 type mismatch: expected float, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowReverseMixedModuloWithActivity.vj` | `vj run --workflow release --input ratio=42.5` (`workflow-reverse-mixed-modulo-with=0.5`) PASS | `bash scripts/workflow/tests/data/scalar/reverse_mixed_modulo_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowReverseMixedModuloWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B642 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B642 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Reverse mixed float-int multiplication with Activity batch B643

The reverse mixed float-int multiplication with Activity owner has a complete
positive and negative pair. With host input `ratio=42.5`, the source-backed VM
and generated native host promote the integer operand, pass `ratio * 2` as the
float Activity argument, and reach `workflow-reverse-mixed-multiply-with=85`.
The invalid string Activity argument is rejected during semantic analysis
before object emission with `Argument 1 type mismatch: expected float, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowReverseMixedMultiplyWithActivity.vj` | `vj run --workflow release --input ratio=42.5` (`workflow-reverse-mixed-multiply-with=85`) PASS | `bash scripts/workflow/tests/data/scalar/reverse_mixed_multiply_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowReverseMixedMultiplyWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B643 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B643 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Reverse mixed float-int subtraction with Activity batch B644

The reverse mixed float-int subtraction with Activity owner has a complete
positive and negative pair. With host input `ratio=42.5`, the source-backed VM
and generated native host promote the integer operand, pass `ratio - 2` as the
float Activity argument, and reach `workflow-reverse-mixed-subtract-with=40.5`.
The invalid string Activity argument is rejected during semantic analysis
before object emission with `Argument 1 type mismatch: expected float, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowReverseMixedSubtractWithActivity.vj` | `vj run --workflow release --input ratio=42.5` (`workflow-reverse-mixed-subtract-with=40.5`) PASS | `bash scripts/workflow/tests/data/scalar/reverse_mixed_subtract_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowReverseMixedSubtractWithActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B644 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B644 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Scalar expression chain with Activity batch B645

The scalar expression chain with Activity owner has a complete positive and
negative pair. With host input `orderId=42`, the source-backed VM and generated
native host preserve the ordered integer operations in
`orderId / 2 + 1 * 2 + 5 % 2`, pass the result to the Activity, and reach
`workflow-scalar-chain-with=24`. The invalid string Activity argument is
rejected during semantic analysis before object emission with `Argument 1 type
mismatch: expected int, got string`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowScalarChainWithActivity.vj` | `vj run --workflow release --input orderId=42` (`workflow-scalar-chain-with=24`) PASS | `bash scripts/workflow/tests/data/scalar/scalar_chain_with_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowScalarChainWithActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B645 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B645 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result mixed numeric addition with Activity batch B646

The schema-result mixed numeric addition with Activity owner has a complete
positive and negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, promote it to float, add `1.5`, and reach
`workflow-schema-result-with-mixed-addition=42.5`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected float, got string`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedAdditionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-mixed-addition=42.5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_mixed_addition_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithMixedAdditionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B646 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B646 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result mixed numeric subtraction with Activity batch B647

The schema-result mixed numeric subtraction with Activity owner has a complete
positive and negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, promote it to float, subtract `1.5`, and
reach `workflow-schema-result-with-mixed-subtraction=39.5`. The invalid string
Activity argument is rejected during semantic analysis before object emission
with `Argument 1 type mismatch: expected float, got string`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedSubtractionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-mixed-subtraction=39.5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_mixed_subtraction_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithMixedSubtractionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B647 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B647 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result mixed numeric multiplication with Activity batch B648

The schema-result mixed numeric multiplication with Activity owner has a
complete positive and negative pair. The source-backed VM and generated native
host read `makePayload().value` as integer `41`, promote it to float, multiply
by `1.5`, and reach `workflow-schema-result-with-mixed-multiplication=61.5`.
The invalid string Activity argument is rejected during semantic analysis
before object emission with `Argument 1 type mismatch: expected float, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedMultiplicationActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-mixed-multiplication=61.5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_mixed_multiplication_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithMixedMultiplicationActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B648 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B648 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result mixed numeric division with Activity batch B649

The schema-result mixed numeric division with Activity owner has a complete
positive and negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, promote it to float, divide by `2.0`, and
reach `workflow-schema-result-with-mixed-division=20.5`. The invalid string
Activity argument is rejected during semantic analysis before object emission
with `Argument 1 type mismatch: expected float, got string`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedDivisionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-mixed-division=20.5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_mixed_division_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithMixedDivisionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B649 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B649 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result mixed numeric modulo with Activity batch B650

The schema-result mixed numeric modulo with Activity owner has a complete
positive and negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, promote it to float, take modulo `2.0`,
and reach `workflow-schema-result-with-mixed-modulo=1`. The invalid string
Activity argument is rejected during semantic analysis before object emission
with `Argument 1 type mismatch: expected float, got string`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMixedModuloActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-mixed-modulo=1`) PASS | `bash scripts/workflow/tests/type/schema/result_with_mixed_modulo_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithMixedModuloActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B650 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B650 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result reverse mixed numeric addition with Activity batch B651

The schema-result reverse mixed numeric addition with Activity owner has a
complete positive and negative pair. The source-backed VM and generated native
host read `makePayload().value` as float `2.5`, add the integer operand `1`, and
reach `workflow-schema-result-with-reverse-addition=3.5`. The invalid string
Activity argument is rejected during semantic analysis before object emission
with `Argument 1 type mismatch: expected float, got string`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithReverseAdditionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-reverse-addition=3.5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_reverse_addition_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithReverseAdditionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B651 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B651 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result reverse mixed numeric division with Activity batch B652

The schema-result reverse mixed numeric division with Activity owner has a
complete positive and negative pair. The source-backed VM and generated native
host read `makePayload().value` as float `2.5`, divide by the integer operand
`2`, and reach `workflow-schema-result-with-reverse-division=1.25`. The invalid
string Activity argument is rejected during semantic analysis before object
emission with `Argument 1 type mismatch: expected float, got string`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithReverseDivisionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-reverse-division=1.25`) PASS | `bash scripts/workflow/tests/type/schema/result_with_reverse_division_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithReverseDivisionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B652 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B652 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result reverse mixed numeric modulo with Activity batch B653

The schema-result reverse mixed numeric modulo with Activity owner has a
complete positive and negative pair. The source-backed VM and generated native
host read `makePayload().value` as float `2.5`, take modulo the integer operand
`2`, and reach `workflow-schema-result-with-reverse-modulo=0.5`. The invalid
string Activity argument is rejected during semantic analysis before object
emission with `Argument 1 type mismatch: expected float, got string`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithReverseModuloActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-reverse-modulo=0.5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_reverse_modulo_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithReverseModuloActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B653 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B653 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result reverse mixed numeric multiplication with Activity batch B654

The schema-result reverse mixed numeric multiplication with Activity owner has
a complete positive and negative pair. The source-backed VM and generated
native host read `makePayload().value` as float `2.5`, multiply by the integer
operand `2`, and reach `workflow-schema-result-with-reverse-multiplication=5`.
The invalid string Activity argument is rejected during semantic analysis
before object emission with `Argument 1 type mismatch: expected float, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithReverseMultiplicationActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-reverse-multiplication=5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_reverse_multiplication_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithReverseMultiplicationActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B654 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B654 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result reverse mixed numeric subtraction with Activity batch B655

The schema-result reverse mixed numeric subtraction with Activity owner has a
complete positive and negative pair. The source-backed VM and generated native
host read `makePayload().value` as float `2.5`, subtract the integer operand
`1`, and reach `workflow-schema-result-with-reverse-subtraction=1.5`. The
invalid string Activity argument is rejected during semantic analysis before
object emission with `Argument 1 type mismatch: expected float, got string`.
Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithReverseSubtractionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-reverse-subtraction=1.5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_reverse_subtraction_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithReverseSubtractionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B655 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B655 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result float addition with Activity batch B656

The schema-result float addition with Activity owner has a complete positive and
negative pair. The source-backed VM and generated native host read
`makePayload().value` as float `2.5`, add `1.5`, and reach
`workflow-schema-result-with-float-addition=4`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected float, got string`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithFloatAdditionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-float-addition=4`) PASS | `bash scripts/workflow/tests/type/schema/result_with_float_addition_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithFloatAdditionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B656 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B656 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result float subtraction with Activity batch B657

The schema-result float subtraction with Activity owner has a complete positive
and negative pair. The source-backed VM and generated native host read
`makePayload().value` as float `2.5`, subtract `0.5`, and reach
`workflow-schema-result-with-float-subtraction=2`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected float, got string`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithFloatSubtractionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-float-subtraction=2`) PASS | `bash scripts/workflow/tests/type/schema/result_with_float_subtraction_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithFloatSubtractionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B657 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B657 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result float multiplication with Activity batch B658

The schema-result float multiplication with Activity owner has a complete
positive and negative pair. The source-backed VM and generated native host read
`makePayload().value` as float `2.5`, multiply by `2.0`, and reach
`workflow-schema-result-with-float-multiplication=5`. The invalid string
Activity argument is rejected during semantic analysis before object emission
with `Argument 1 type mismatch: expected float, got string`. Formatter and
native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithFloatMultiplicationActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-float-multiplication=5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_float_multiplication_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithFloatMultiplicationActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B658 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B658 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result float division with Activity batch B659

The schema-result float division with Activity owner has a complete positive
and negative pair. The source-backed VM and generated native host read
`makePayload().value` as float `2.5`, divide by `0.5`, and reach
`workflow-schema-result-with-float-division=5`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected float, got string`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithFloatDivisionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-float-division=5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_float_division_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithFloatDivisionActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B659 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B659 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result float modulo with Activity batch B660

The schema-result float modulo with Activity owner has a complete positive and
negative pair. The source-backed VM and generated native host read
`makePayload().value` as float `2.5`, take modulo `1.0`, and reach
`workflow-schema-result-with-float-modulo=0.5`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected float, got string`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithFloatModuloActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-float-modulo=0.5`) PASS | `bash scripts/workflow/tests/type/schema/result_with_float_modulo_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithFloatModuloActivityExternal.vj` PASS | `workflowFloatInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got string`); nonzero exit confirmed | positive + invalid files PASS | B660 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B660 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result scalar arithmetic with Activity batch B661

The schema-result scalar arithmetic with Activity owner has a complete positive
and negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, add `1`, and reach
`workflow-schema-result-with-arithmetic=42`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithArithmeticActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-arithmetic=42`) PASS | `bash scripts/workflow/tests/type/schema/result_with_arithmetic_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithArithmeticActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B661 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B661 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result subtraction with Activity batch B662

The schema-result subtraction with Activity owner has a complete positive and
negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, subtract `1`, and reach
`workflow-schema-result-with-subtraction=40`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithSubtractionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-subtraction=40`) PASS | `bash scripts/workflow/tests/type/schema/result_with_subtraction_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithSubtractionActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B662 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B662 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result division with Activity batch B663

The schema-result division with Activity owner has a complete positive and
negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, divide by `1`, and reach
`workflow-schema-result-with-division=41`. The invalid string Activity argument
is rejected during semantic analysis before object emission with `Argument 1
type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithDivisionActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-division=41`) PASS | `bash scripts/workflow/tests/type/schema/result_with_division_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithDivisionActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B663 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B663 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result modulo with Activity batch B664

The schema-result modulo with Activity owner has a complete positive and
negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, take modulo `1`, and reach
`workflow-schema-result-with-modulo=0`. The invalid string Activity argument is
rejected during semantic analysis before object emission with `Argument 1 type
mismatch: expected int, got string`. Formatter and native LSP positive/negative
cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithModuloActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-modulo=0`) PASS | `bash scripts/workflow/tests/type/schema/result_with_modulo_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithModuloActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B664 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B664 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result multiplication with Activity batch B665

The schema-result multiplication with Activity owner has a complete positive
and negative pair. The source-backed VM and generated native host read
`makePayload().value` as integer `41`, multiply by `1`, and reach
`workflow-schema-result-with-multiplication=41`. The invalid string Activity
argument is rejected during semantic analysis before object emission with
`Argument 1 type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultWithMultiplicationActivity.vj` | `vj run --workflow release` (`workflow-schema-result-with-multiplication=41`) PASS | `bash scripts/workflow/tests/type/schema/result_with_multiplication_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultWithMultiplicationActivityExternal.vj` PASS | `workflowIntegerInputWithActivityInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B665 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B665 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result expression output batch B666

The schema-result expression output owner has a complete positive and negative
pair. The source-backed VM and generated native host read
`makePayload().value`, add `1`, and publish `output result=42`. The new invalid
companion `workflowSchemaResultExpressionInvalid.vj` is rejected during
semantic analysis before object emission with `Invalid operand types for binary
operator`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultExpression.vj` | `vj run --workflow release` (`output result=42`) PASS | `bash scripts/workflow/tests/type/schema/result_expression.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultExpression.vj` PASS | `workflowSchemaResultExpressionInvalid.vj` rejected during semantic analysis (`Invalid operand types for binary operator`); nonzero exit confirmed | positive + invalid files PASS | B666 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B666 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result aggregate sink batch B667

The schema-result aggregate sink owner has a complete positive and negative
pair. The source-backed VM and generated native host materialize
`makeEnvelope().values` as `[41,42]` and deliver the identical aggregate to
`output`, `publish`, and `artifact`. The new invalid companion
`workflowSchemaResultAggregateSinkInvalid.vj` is rejected during semantic
analysis before object emission with `Array element type mismatch: expected int,
got string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultAggregateSink.vj` | `vj run --workflow release` (`output/publish/artifact=[41,42]`) PASS | `bash scripts/workflow/tests/type/schema/result_aggregate_sink.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultAggregateSink.vj` PASS | `workflowSchemaResultAggregateSinkInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B667 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B667 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Schema-result named aggregate sink batch B668

The schema-result named aggregate sink owner has a complete positive and
negative pair. The source-backed VM and generated native host materialize
`makeEnvelope().payload` as `{"value":41}` and deliver the identical named
aggregate to `output`, `publish`, and `artifact`. The new invalid companion
`workflowSchemaResultNamedAggregateSinkInvalid.vj` is rejected during semantic
analysis before object emission with `Field type mismatch: expected int, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowSchemaResultNamedAggregateSink.vj` | `vj run --workflow release` (`output/publish/artifact={"value":41}`) PASS | `bash scripts/workflow/tests/type/schema/result_named_aggregate_sink.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowSchemaResultNamedAggregateSink.vj` PASS | `workflowSchemaResultNamedAggregateSinkInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B668 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B668 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Imported schema-result sinks batch B669

The imported schema-result sink owner has a complete positive and negative pair.
The source-backed VM and generated native host resolve the imported envelope
member as integer `41` and deliver the identical value to `output`, `publish`,
and `artifact`. The new invalid companion
`workflowImportedSchemaResultSinksInvalid.vj` is rejected during semantic
analysis before object emission with `Invalid operand types for binary
operator`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedSchemaResultSinks.vj` | `vj run --workflow release` (`output/publish/artifact=41`) PASS | `bash scripts/workflow/tests/module/imported/schema_result_sinks.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowImportedSchemaResultSinks.vj` PASS | `workflowImportedSchemaResultSinksInvalid.vj` rejected during semantic analysis (`Invalid operand types for binary operator`); nonzero exit confirmed | positive + invalid files PASS | B669 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B669 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Nested alias schema-result member batch B670

The nested alias schema-result member owner has a complete positive and
negative pair. The source-backed VM and generated native host resolve
`makeEnvelope().address.city` through `AddressAlias` and reach
`output city=Singapore`. The new invalid companion
`workflowNestedAliasSchemaResultInvalid.vj` is rejected during semantic
analysis before object emission with `Field type mismatch: expected string, got
int`. The positive and negative fixtures were normalized by `vjfmt`; formatter
and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNestedAliasSchemaResult.vj` | `vj run --workflow release` (`output city=Singapore`) PASS | `bash scripts/workflow/tests/data/destructuring/nested_alias_schema_result.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowNestedAliasSchemaResult.vj` PASS | `workflowNestedAliasSchemaResultInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected string, got int`); nonzero exit confirmed | positive + invalid files PASS after canonical formatting | B670 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B670 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Nullable schema-result sinks batch B671

The nullable schema-result sink owner has a complete positive and negative pair.
The source-backed VM and generated native host preserve `null` through
`output`, `publish`, and `artifact`, and preserve the nullable aggregate
`[41,null,42]` through the corresponding three sinks. The new invalid companion
`workflowNullableSchemaResultInvalid.vj` is rejected during semantic analysis
before object emission with `Array element type mismatch: expected int?, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNullableSchemaResult.vj` | `vj run --workflow release` (`null` and `[41,null,42]` across sinks) PASS | `bash scripts/workflow/tests/type/nullable/nullable_schema_result.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowNullableSchemaResult.vj` PASS | `workflowNullableSchemaResultInvalid.vj` rejected during semantic analysis (`Array element type mismatch: expected int?, got string`); nonzero exit confirmed | positive + invalid files PASS after canonical formatting | B671 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B671 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Dynamic schema-result member-key batch B672

The dynamic schema-result member-key owner has a complete positive and
negative pair. The source-backed VM and generated macOS arm64 native host
resolve `makeEnvelope().payload[field][position]` with `field=items` and
`position=0`, delivering the identical JSON object
`{"value":42,"label":"ready"}` to `output`. The invalid companion uses an
integer `field` selector and is rejected before workflow IR/native object
publication on both VM and native paths with the owning lowering diagnostic
(`Workflow entry 'release' cannot be lowered`, error 5). Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowDynamicSchemaResultMemberKey.vj` | `vj run --workflow release --input field=items --input position=0` (`output selected={"value":42,"label":"ready"}`) PASS | `bash scripts/workflow/tests/expression/dynamic/dynamic_result_member_key.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowDynamicSchemaResultMemberKey.vj` PASS | `workflowDynamicSchemaResultMemberKeyInvalid.vj` rejected on VM and native object paths (both nonzero; error 5) | positive + invalid files PASS | B672 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B672 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Generic named-schema evaluator-sinks batch B673

The generic named-schema evaluator-sinks owner has a complete positive and
negative pair. The source-backed VM and generated macOS arm64 native host
instantiate `identity<Payload>` and deliver the same structured values to
`output`, `publish`, and `artifact`: `{"value":41,"tags":["ready"]}`,
`{"value":42,"tags":["published"]}`, and
`{"value":43,"tags":["packaged"]}`. The invalid companion is rejected
during semantic analysis before workflow IR/native object publication with
`Field type mismatch: expected int, got string`. Formatter and native LSP
positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowGenericNamedSchemaEvaluatorSinks.vj` | `vj run --workflow release` (three structured sinks) PASS | `bash scripts/workflow/tests/type/schema/generic_named_schema_evaluator_sinks.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowGenericNamedSchemaEvaluatorSinks.vj` PASS | `workflowGenericNamedSchemaEvaluatorSinksInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B673 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B673 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Named-schema evaluator-sinks batch B674

The named-schema evaluator-sinks owner has a complete positive and negative
pair. The source-backed VM and generated macOS arm64 native host execute
`makePayload()` three times and deliver the identical structured value
`{"value":41,"tags":["ready"]}` to `output`, `publish`, and `artifact`.
The invalid companion is rejected during semantic analysis before workflow
IR/native object publication with `Field type mismatch: expected int, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowNamedSchemaEvaluatorSinks.vj` | `vj run --workflow release` (three structured sinks) PASS | `bash scripts/workflow/tests/type/schema/named_evaluator_sinks.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowNamedSchemaEvaluatorSinks.vj` PASS | `workflowNamedSchemaEvaluatorSinksInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B674 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B674 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Imported generic-alias input Activity-argument batch B675

The imported generic-alias input Activity-argument owner has a complete
positive and negative pair. The source-backed VM host target passed its
`12/12` build and execution matrix, and the generated macOS arm64 native host
folded the imported alias module and delivered the typed
`EnvelopeAlias<Order>` JSON input to `consume`. The invalid companion uses
`EnvelopeAlias<Wrong>` and is rejected during semantic analysis before
workflow IR/native object publication with the owning argument-type mismatch
diagnostic. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedGenericAliasInputActivityArgument.vj` | `zig build test-workflow-source-vm-host --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/module/imported/generic_alias_input_activity_argument.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowImportedGenericAliasInputActivityArgument.vj` PASS | `workflowImportedGenericAliasInputActivityArgumentInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedEnvelope<Order>, got ImportedEnvelope<Wrong>`); nonzero exit confirmed | positive + invalid files PASS | B675 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B675 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## MAP aggregate-result projection batch B676

The MAP aggregate-result projection owner has a complete positive and negative
pair. The source-backed fan-out VM target passed its `12/12` matrix, and the
generated macOS arm64 native host enumerated three records, materialized the
MAP result, and delivered the indexed values to `output`, `publish`, and
`artifact`. The invalid companion uses a string selector for an integer MAP
result and is rejected during semantic analysis before workflow IR/native
object publication with `Array index must be integer`. Formatter and native
LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultProjection.vj` | `zig build test-workflow-source-vm-fanout --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultProjection.vj` PASS | `workflowMapAggregateResultProjectionInvalid.vj` rejected during semantic analysis (`Array index must be integer`); nonzero exit confirmed | positive + invalid files PASS | B676 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B676 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Imported MAP aggregate-result projection batch B677

The imported MAP aggregate-result projection owner has a complete positive and
negative pair. The source-backed fan-out VM target passed its `12/12` matrix,
and the generated macOS arm64 native host folded the imported generic-schema
modules, materialized both imported MAP result families, and delivered their
indexed member values to the three sinks. The invalid companion uses a string
selector for an integer MAP result and is rejected during semantic analysis
before workflow IR/native object publication with `Array index must be
integer`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultImportedProjection.vj` | `zig build test-workflow-source-vm-fanout --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/imported_result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultImportedProjection.vj` PASS | `workflowMapAggregateResultImportedProjectionInvalid.vj` rejected during semantic analysis (`Array index must be integer`); nonzero exit confirmed | positive + invalid files PASS | B677 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B677 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Once idempotency-key batch B678

The once idempotency-key owner has a complete positive and negative pair. The
source-backed once target passed its `12/12` matrix, and the generated macOS
arm64 native source host passed the canonical `parallel` + `once` execution.
The invalid companion supplies a computed idempotency key; both VM/native
build paths reject it during parsing with `Idempotency key must be a string
literal`, before Workflow IR/native object publication. The positive fixture
is formatter-clean; the negative fixture is an intentional parser-negative
and is therefore expected to be rejected by `vjfmt` rather than reported as a
formatting pass. Native LSP accepts the positive case and publishes the
negative diagnostic.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowOnceIdempotency.vj` | `zig build test-workflow-source-vm-once --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/control/once/source.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowOnceIdempotency.vj` PASS | `workflowOnceIdempotencyInvalid.vj` rejected during parsing (`Idempotency key must be a string literal`); nonzero exit confirmed | positive `vjfmt --check` PASS; negative expected parser rejection | B678 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B678 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Recursive generic schema-result sinks batch B679

The recursive generic schema-result sink owner has a complete positive and
negative pair. The source-backed VM host target passed its `12/12` matrix, and
the generated macOS arm64 native host materialized the recursive
`Tree<int>` result from `makeTree()` and delivered its `children` aggregate to
`output`, `publish`, and `artifact`. The invalid companion returns a string
for the recursive `int` value and is rejected during semantic analysis before
workflow IR/native object publication with `Field type mismatch: expected int,
got string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveGenericSchemaResultSinks.vj` | `zig build test-workflow-source-vm-host --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/type/recursive/recursive_generic_schema_result_sinks.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowRecursiveGenericSchemaResultSinks.vj` PASS | `workflowRecursiveGenericSchemaResultSinksInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B679 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B679 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Recursive generic Activity-argument batch B680

The recursive generic Activity-argument owner has a complete positive and
negative pair. The source-backed VM target passed its `12/12` matrix, and the
generated macOS arm64 native host delivered the recursive nullable
`Tree<int>` aggregate to `consume`. The invalid companion supplies a string
for the recursive integer leaf and is rejected during semantic analysis before
workflow IR/native object publication with `Field type mismatch: expected int?,
got string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveGenericActivityArgument.vj` | `zig build test-workflow-source-vm-recursive-generic-activity --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/type/recursive/recursive_generic_activity.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowRecursiveGenericActivityArgument.vj` PASS | `workflowRecursiveGenericActivityArgumentInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int?, got string`); nonzero exit confirmed | positive + invalid files PASS | B680 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B680 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Recursive schema-result sinks batch B681

The recursive schema-result sink owner has a complete positive and negative
pair. The source-backed VM target passed its `12/12` matrix, and the generated
macOS arm64 native host materialized the recursive `Tree` result from
`makeTree()` and delivered its `children` aggregate to `output`, `publish`,
and `artifact`. The invalid companion returns a string for the recursive
integer leaf and is rejected during semantic analysis before workflow
IR/native object publication with `Field type mismatch: expected int, got
string`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowRecursiveSchemaResultSinks.vj` | `zig build test-workflow-source-vm-recursive-schema-result-sinks --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/type/recursive/recursive_schema_result_sinks.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowRecursiveSchemaResultSinks.vj` PASS | `workflowRecursiveSchemaResultSinksInvalid.vj` rejected during semantic analysis (`Field type mismatch: expected int, got string`); nonzero exit confirmed | positive + invalid files PASS | B681 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B681 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Fixed-array MAP input batch B682

The fixed-array MAP input owner has a complete positive and negative evidence
pair. The current source-backed VM host target passed `12/12`, and the current
native object emission succeeded for `workflowMapWithFixedIntArrayInput.vj`.
The negative fixed-array corpus fixture was rejected during semantic analysis
before object publication with `Argument 2 type mismatch: expected [int; 3],
got [[int; 2]; 2]`; native `vjls` and formatter checks pass for both cases.
The canonical workflow plan's fixed-array ABI revalidation (2026-08-14/15)
also records the dedicated macOS arm64 native host execution for this exact
owner and its fixed-array negative gate; that historical native-host evidence
is retained explicitly rather than represented as a native-host rerun in this
batch.

| Fixture/owner | VM source host | Native evidence | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapWithFixedIntArrayInput.vj` | `zig build test-workflow-source-vm-host --summary all` (`12/12`) PASS | current object emission PASS; canonical plan fixed-array native-host revalidation PASS | `workflowMapWithFixedIntArrayInputInvalid.vj` rejected during semantic analysis (`Argument 2 type mismatch: expected [int; 3], got [[int; 2]; 2]`); nonzero exit confirmed | positive + invalid files PASS | B682 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B682 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Reduce-result projection Activity-arguments batch B683

The reduce-result projection Activity-arguments owner has a complete positive
and negative pair. The dedicated source-backed VM target passed its `12/12`
matrix, and the generated macOS arm64 native host preserved typed projections
from both applied `Envelope<Order>` and recursive `Tree<int>` reducer results
through direct and `with` Activity arguments. The invalid companion uses a
string selector for an indexed recursive result and is rejected during
semantic analysis before workflow IR/native object publication with `Array
index must be integer`. Formatter and native LSP positive/negative cases pass.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowReduceResultProjectionActivityArguments.vj` | `zig build test-workflow-source-vm-reduce-projection-activity-arguments --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/control/reduce/projection_activity_arguments.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowReduceResultProjectionActivityArguments.vj` PASS | `workflowReduceResultProjectionActivityArgumentsInvalid.vj` rejected during semantic analysis (`Array index must be integer`); nonzero exit confirmed | positive + invalid files PASS | B683 positive + invalid: 2 cases passed |

The focused inventory, evidence-index, and whitespace gates also pass:

```text
python3 scripts/workflow/gates/check_workflow_vm_native_parity_inventory.py: PASS
python3 scripts/workflow/gates/check_workflow_evidence_index.py: PASS
git diff --check: PASS
```

B683 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: imported reduce-result projection Activity arguments

The imported reduce-result projection Activity-argument owner was revalidated
as one focused macOS arm64 batch. The source-backed VM target
`test-workflow-source-vm-imported-reduce-projection-activity-arguments` passed
with an independent `12/12` build summary. The generated-native host script
`test_workflow_imported_reduce_projection_activity_arguments_native.sh`
completed native object emission, linking, and host execution successfully.
The paired invalid fixture was rejected during semantic analysis before native
object publication with `Array index must be integer` and a nonzero exit.
Both positive and intentional-negative fixtures passed `vjfmt --check`, and
the exact native `vjls` corpus passed `2/2` cases. The focused parity inventory,
evidence-index checker, and whitespace gate also passed.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowImportedReduceResultProjectionActivityArguments.vj` | `zig build test-workflow-source-vm-imported-reduce-projection-activity-arguments --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/control/misc/imported_reduce_projection_activity_arguments.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowImportedReduceResultProjectionActivityArguments.vj` PASS | `workflowImportedReduceResultProjectionActivityArgumentsInvalid.vj` rejected during semantic analysis (`Array index must be integer`); nonzero exit confirmed | positive + invalid files PASS | positive + invalid: 2 cases passed |

B684 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: structured MAP/reduce-result Activity arguments

The local structured MAP/reduce-result Activity-argument owner was revalidated
as one focused macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, including the structured result Activity-argument
assertions. The generated-native host path used the existing
`test_workflow_map_result_projection_native.sh` owner with the canonical
structured-result fixture override and passed native object emission, linking,
and host execution. The paired invalid fixture was rejected during semantic
analysis before native object publication with `Argument 1 type mismatch:
expected Payload, got object` and a nonzero exit. Both positive and
intentional-negative fixtures passed `vjfmt --check`, and the exact native
`vjls` corpus passed `2/2` cases. The focused parity inventory,
evidence-index checker, and whitespace gate also passed.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceStructuredResultActivityArguments.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceStructuredResultActivityArguments.vj` PASS | `workflowMapReduceStructuredResultActivityArgumentsInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected Payload, got object`); nonzero exit confirmed | positive + invalid files PASS | positive + invalid: 2 cases passed |

B685 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: imported structured MAP/reduce-result Activity arguments

The imported structured MAP/reduce-result Activity-argument owner was
revalidated as one focused macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, including the imported structured-result Activity
assertions. The generated-native host path used the existing
`test_workflow_map_result_projection_native.sh` owner with the canonical
imported structured-result fixture override and passed native object emission,
linking, and host execution. The paired invalid fixture was rejected during
semantic analysis before native object publication with `Argument 1 type
mismatch: expected ImportedEnvelope<Order>, got ImportedTree<int>` and a
nonzero exit. Both positive and intentional-negative fixtures passed
`vjfmt --check`, and the exact native `vjls` corpus passed `2/2` cases. The
focused parity inventory, evidence-index checker, and whitespace gate also
passed.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceImportedStructuredResultActivityArguments.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceImportedStructuredResultActivityArguments.vj` PASS | `workflowMapReduceImportedStructuredResultActivityArgumentsInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected ImportedEnvelope<Order>, got ImportedTree<int>`); nonzero exit confirmed | positive + invalid files PASS | positive + invalid: 2 cases passed |

B686 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: typed MAP aggregate Activity arguments

The typed MAP aggregate Activity-argument owner was revalidated as one focused
macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, including the aggregate-argument assertions. The
generated-native host path used the existing
`test_workflow_map_result_projection_native.sh` owner with the canonical MAP
aggregate fixture override and passed native object emission, linking, and
host execution. The paired invalid fixture was rejected during semantic
analysis before native object publication with `Argument 1 type mismatch:
expected [Payload], got [object]` and a nonzero exit. Both positive and
intentional-negative fixtures passed `vjfmt --check`, and the exact native
`vjls` corpus passed `2/2` cases. The focused parity inventory,
evidence-index checker, and whitespace gate also passed.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultActivityArguments.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultActivityArguments.vj` PASS | `workflowMapAggregateResultActivityArgumentsInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected [Payload], got [object]`); nonzero exit confirmed | positive + invalid files PASS | positive + invalid: 2 cases passed |

B687 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: imported typed MAP aggregate Activity arguments

The imported typed MAP aggregate Activity-argument owner was revalidated as
one focused macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, including the imported aggregate-argument assertions.
The generated-native host path used the existing
`test_workflow_map_result_projection_native.sh` owner with the canonical
imported MAP aggregate fixture override and passed native object emission,
linking, and host execution. The paired invalid fixture was rejected during
semantic analysis before native object publication with `Argument 1 type
mismatch: expected [ImportedEnvelope<Order>], got [ImportedTree<int>]` and a
nonzero exit. Both positive and intentional-negative fixtures passed
`vjfmt --check`, and the exact native `vjls` corpus passed `2/2` cases. The
focused parity inventory, evidence-index checker, and whitespace gate also
passed.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultImportedActivityArguments.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultImportedActivityArguments.vj` PASS | `workflowMapAggregateResultImportedActivityArgumentsInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected [ImportedEnvelope<Order>], got [ImportedTree<int>]`); nonzero exit confirmed | positive + invalid files PASS | positive + invalid: 2 cases passed |

B688 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: typed MAP/reduce-result Activity arguments

The typed scalar MAP/reduce-result Activity-argument owner was revalidated as
one focused macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, including the typed reduce-result Activity assertions.
The generated-native host path used the existing
`test_workflow_map_result_projection_native.sh` owner with the canonical typed
reduce-result fixture override and passed native object emission, linking, and
host execution. The paired invalid fixture was rejected during semantic
analysis before native object publication with `Argument 1 type mismatch:
expected float, got bool` and a nonzero exit. Both positive and
intentional-negative fixtures passed `vjfmt --check`, and the exact native
`vjls` corpus passed `2/2` cases. The focused parity inventory,
evidence-index checker, and whitespace gate also passed.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceTypedResultActivityArguments.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceTypedResultActivityArguments.vj` PASS | `workflowMapReduceTypedResultActivityArgumentsInvalid.vj` rejected during semantic analysis (`Argument 1 type mismatch: expected float, got bool`); nonzero exit confirmed | positive + invalid files PASS | positive + invalid: 2 cases passed |

B689 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: typed MAP aggregate projection sinks

The typed MAP aggregate projection-sink owner was revalidated as one focused
macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, including the typed projection assertions. The
generated-native host path used the existing
`test_workflow_map_result_projection_native.sh` owner with the canonical typed
projection fixture override and passed native object emission, linking, and
host execution. The paired invalid fixture was rejected during semantic
analysis before native object publication with `Array index must be integer`
and a nonzero exit. Both positive and intentional-negative fixtures passed
`vjfmt --check`, and the exact native `vjls` corpus passed `2/2` cases. The
focused parity inventory, evidence-index checker, and whitespace gate also
passed.

| Fixture/owner | VM source host | Generated native host | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultTypedProjection.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultTypedProjection.vj` PASS | `workflowMapAggregateResultTypedProjectionInvalid.vj` rejected during semantic analysis (`Array index must be integer`); nonzero exit confirmed | positive + invalid files PASS | positive + invalid: 2 cases passed |

B690 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: scalar MAP aggregate result bindings

The scalar MAP aggregate result-binding owner was revalidated as one focused
macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, including float, bool, string, and null aggregate
result bindings. The generated-native host path using
`test_workflow_map_result_projection_native.sh` with the scalar fixture
override passed native object emission, linking, and host execution. The
paired `workflowMapAggregateResultInvalidReturn.vj` boundary was also tested
through the native host rejection path: native object emission is intentionally
successful, while host execution rejects the incompatible returned aggregate;
the dedicated script reports `workflow non-nullable map result rejection
native host: PASS`. This is a runtime-host rejection, not a semantic compile
rejection. Both fixtures passed `vjfmt --check`, and the exact native `vjls`
corpus passed `2/2` cases. The focused parity inventory, evidence-index
checker, and whitespace gate also passed.

| Fixture/owner | VM source host | Generated native host | Negative runtime boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultScalarTypes.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultScalarTypes.vj` PASS | `workflowMapAggregateResultInvalidReturn.vj` emits an object and is rejected by the native host; dedicated rejection script PASS | positive + invalid-return files PASS | positive + invalid-return: 2 cases passed |

B691 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: object MAP aggregate result bindings

The object/Payload MAP aggregate result-binding owner was revalidated as one
focused macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, including object and Payload aggregate output bindings.
The generated-native host path using
`test_workflow_map_result_projection_native.sh` with the object-types fixture
override passed native object emission, linking, and host execution. The
incompatible-return boundary was tested through the native host rejection
path: `workflowMapAggregateResultInvalidReturn.vj` emits an object and the
dedicated native rejection script reports PASS. This is a runtime-host
rejection, not a semantic compile rejection. Both fixtures passed
`vjfmt --check`, and the exact native `vjls` corpus passed `2/2` cases. The
focused parity inventory, evidence-index checker, and whitespace gate also
passed.

| Fixture/owner | VM source host | Generated native host | Negative runtime boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultObjectTypes.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultObjectTypes.vj` PASS | `workflowMapAggregateResultInvalidReturn.vj` is rejected by the native host after object emission; dedicated rejection script PASS | positive + invalid-return files PASS | positive + invalid-return: 2 cases passed |

B692 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Negative-only owner closure: MAP/reduce reducer-result mismatch

The reducer-result mismatch owner was closed as an intentional negative-only
boundary. `workflowMapReduceReducerResultMismatch.vj` is rejected during
semantic analysis before Workflow IR/native object publication with
`Workflow reduce reducer parameters and result must match the MAP element
type`, and the command exits nonzero. This owner has no VM/native terminal
execution because successful lowering is precisely the forbidden outcome.
The source passes the formatter policy, the exact native `vjls` corpus passes
`1/1`, and the focused parity inventory, evidence-index checker, and
whitespace gate also pass.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapReduceReducerResultMismatch.vj` | N/A by negative-only contract; no object was published | semantic rejection before IR/object publication (`Workflow reduce reducer parameters and result must match the MAP element type`); nonzero exit confirmed | source PASS | 1 case passed |

B693 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Negative-only owner closure: MAP/reduce reducer schema mismatch

The reducer schema-mismatch owner was closed as an intentional negative-only
boundary. `workflowMapReduceReducerSchemaMismatch.vj` is rejected during
semantic analysis before Workflow IR/native object publication with
`Workflow reduce reducer parameters and result must match the MAP element
type`, and the command exits nonzero. VM/native terminal execution is not
applicable because successful lowering is the forbidden outcome. The source
passes the formatter policy, the exact native `vjls` corpus passes `1/1`, and
the focused parity inventory, evidence-index checker, and whitespace gate also
pass.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapReduceReducerSchemaMismatch.vj` | N/A by negative-only contract; no object was published | semantic rejection before IR/object publication (`Workflow reduce reducer parameters and result must match the MAP element type`); nonzero exit confirmed | source PASS | 1 case passed |

B694 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Negative-only owner closure: MAP/reduce reducer parameter mismatch

The reducer-parameter mismatch owner was closed as an intentional
negative-only boundary. `workflowMapReduceReducerParameterMismatch.vj` is
rejected during semantic analysis before Workflow IR/native object
publication with `Workflow reduce reducer parameters and result must match the
MAP element type`, and the command exits nonzero. VM/native terminal execution
is not applicable because successful lowering is the forbidden outcome. The
source passes the formatter policy, the exact native `vjls` corpus passes
`1/1`, and the focused parity inventory, evidence-index checker, and
whitespace gate also pass.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapReduceReducerParameterMismatch.vj` | N/A by negative-only contract; no object was published | semantic rejection before IR/object publication (`Workflow reduce reducer parameters and result must match the MAP element type`); nonzero exit confirmed | source PASS | 1 case passed |

B695 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: MAP/reduce result bindings

The canonical MAP/reduce result-binding owner was revalidated as one focused
macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, and the dedicated
`test_workflow_map_reduce_result_bindings_native.sh` path passed native object
emission, linking, and host execution. The positive fixture covers a reduced
Activity result forwarded to an Activity, `output`, `publish`, and `artifact`.
This canonical owner has no independent invalid fixture; the related reducer
parameter/result/schema negative boundaries are explicitly closed separately
by B693–B695 and are not counted again here. The positive source passes
`vjfmt --check`, the exact native `vjls` corpus passes `1/1`, and the focused
parity inventory, evidence-index checker, and whitespace gate also pass.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceResultBindings.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/control/misc/map_reduce_result_bindings.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceResultBindings.vj` PASS | No independent invalid fixture for this owner; related reducer mismatch owners are separately closed in B693–B695 | positive source PASS | positive: 1 case passed |

B696 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: local generic-recursive MAP aggregate sinks

The local generic-recursive MAP aggregate sink owner was revalidated as one
focused macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, and the existing
`test_workflow_map_result_projection_native.sh` path with the canonical
generic-recursive fixture override passed native object emission, linking, and
host execution. The positive source passes `vjfmt --check`, the exact native
`vjls` corpus passes `1/1`, and the focused parity inventory, evidence-index
checker, and whitespace gate also pass. Snapshot/suspension variants are not
silently included; they remain separate owners requiring their dedicated
resume host evidence.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultGenericRecursive.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultGenericRecursive.vj` PASS | No independent invalid fixture for this owner; snapshot/suspension boundaries remain separate | positive source PASS | positive: 1 case passed |

B697 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: imported generic-recursive MAP aggregate sinks

The imported generic-recursive MAP aggregate sink owner was revalidated as one
focused macOS arm64 batch. The source-backed
`test-workflow-source-vm-fanout-durable` target passed with an independent
`12/12` build summary, and the existing
`test_workflow_map_result_projection_native.sh` path with the canonical
imported generic-recursive fixture override passed native object emission,
linking, and host execution. The positive source passes `vjfmt --check`, the
exact native `vjls` corpus passes `1/1`, and the focused parity inventory,
evidence-index checker, and whitespace gate also pass. Snapshot/suspension
variants are not silently included; they remain separate owners requiring
dedicated resume host evidence.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapAggregateResultImportedGenericRecursive.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapAggregateResultImportedGenericRecursive.vj` PASS | No independent invalid fixture for this owner; snapshot/suspension boundaries remain separate | positive source PASS | positive: 1 case passed |

B698 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: local object MAP/reduce execution

The canonical local object MAP/reduce owner was revalidated as one focused
macOS arm64 batch. The source-backed VM host target passed with an independent
`12/12` build summary and asserts three `records` items produce the exact
`{"value":1}` JSON result for every local MAP item and for the local reducer.
The generated-native host path was extended with an explicit no-sink local
object MAP/reduce assertion and passed against the canonical fixture. The
direct CLI `vj run` path is intentionally not used as VM evidence because this
fixture requires host-provided `records` enumeration and item callbacks. The
positive source passes `vjfmt --check`, the exact native `vjls` corpus passes
`1/1`, and the focused parity inventory, evidence-index checker, and
whitespace gate also pass. No independent invalid fixture exists for this
owner.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceObjects.vj` | `zig build test-workflow-source-vm-host --summary all` (`12/12`) PASS; local object MAP/reduce assertions included | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceObjects.vj` PASS | No independent invalid fixture for this owner | positive source PASS | positive: 1 case passed |

B699 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: local scalar MAP/reduce execution

The canonical local scalar MAP/reduce owner was revalidated as one focused
macOS arm64 batch. The source-backed VM host target passed with an independent
`12/12` build summary and covers local MAP/reduce result slots across scalar
returns. The generated-native host path now has an explicit no-sink assertion
for the canonical four-family fixture (`float`, `bool`, `string`, and `null`)
and passed against `workflowMapReduceScalars.vj`; local Activities execute in
the generated program, so the host callback count remains zero by design. The
positive source passes `vjfmt --check`, the exact native `vjls` corpus passes
`2/2` including the paired invalid fixture, and the focused parity inventory,
evidence-index checker, and whitespace gate also pass. No independent invalid
fixture exists for this positive owner; the paired scalar invalid fixture is
used for the editor diagnostic boundary.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceScalars.vj` | `zig build test-workflow-source-vm-host --summary all` (`12/12`) PASS; local scalar MAP/reduce result assertions included | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceScalars.vj` PASS | Paired `workflowMapReduceScalarsInvalid.vj` remains a separate negative owner | positive source PASS | positive + paired invalid: `2/2` passed |

B700 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: MAP/reduce snapshot persistence

The canonical MAP/reduce snapshot owner was revalidated as one focused macOS
arm64 batch. The source-backed durable VM target passed with an independent
`12/12` build summary and covers snapshot serialization, SQLite save/close,
reopen/load, restore, MAP result recovery, reduce result recovery, and final
suspension resume. The generated-native source host path passed against
`workflowMapReduceSnapshot.vj` through the same save/restore sequence and
asserted the recovered `7, 7, 7` MAP results and reduced `21` result. The
positive source passes `vjfmt --check`, the exact native `vjls` corpus passes
`1/1`, and the focused parity inventory, evidence-index checker, and
whitespace gate also pass. Snapshot variants with external work or schemas
remain separate owners and are not silently included. No independent invalid
fixture exists for this owner.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceSnapshot.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/infrastructure/source/native_host.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceSnapshot.vj` PASS | No independent invalid fixture for this owner; external/schema snapshot variants remain separate | positive source PASS | positive: 1 case passed |

B701 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: external MAP/reduce snapshot recovery

The canonical external MAP/reduce snapshot owner was revalidated as one
focused macOS arm64 batch. The source-backed durable VM target passed with an
independent `12/12` build summary and covers a MAP whose external Activity is
in flight at checkpoint time, durable snapshot serialization and restore, the
recovered Activity result, and final wait resume. The generated-native source
host path passed against `workflowMapReduceSnapshotExternal.vj` through the
same mid-MAP checkpoint and restore boundary. The positive source passes
`vjfmt --check`, the exact native `vjls` corpus passes `1/1`, and the focused
parity inventory, evidence-index checker, and whitespace gate also pass. The
generic/schema external snapshot variants remain separate owners and are not
silently included. No independent invalid fixture exists for this owner.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceSnapshotExternal.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/infrastructure/source/native_host.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceSnapshotExternal.vj` PASS | No independent invalid fixture for this owner; generic/schema external variants remain separate | positive source PASS | positive: 1 case passed |

B702 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: named-schema external MAP/reduce snapshot

The canonical named-schema external MAP/reduce snapshot owner was revalidated
as one focused macOS arm64 batch. The source-backed durable VM target passed
with an independent `12/12` build summary. The generated-native source host
path passed against `workflowMapReduceSnapshotNamedSchemaExternal.vj`,
including the mid-MAP checkpoint, durable restore, recovered `Payload` schema
identity, MAP values, reducer result, and final wait resume. The positive
source passes `vjfmt --check`, the exact native `vjls` corpus passes `1/1`, and
the focused parity inventory, evidence-index checker, and whitespace gate also
pass. Generic, recursive, and imported schema snapshot variants remain
separate owners. No independent invalid fixture exists for this owner.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceSnapshotNamedSchemaExternal.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/infrastructure/source/native_host.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceSnapshotNamedSchemaExternal.vj` PASS | No independent invalid fixture for this owner; generic/recursive/imported variants remain separate | positive source PASS | positive: 1 case passed |

B703 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: generic-schema external MAP/reduce snapshot

The canonical generic-schema external MAP/reduce snapshot owner was
revalidated as one focused macOS arm64 batch. The source-backed durable VM
target passed with an independent `12/12` build summary. The generated-native
source host path passed against
`workflowMapReduceSnapshotGenericSchemaExternal.vj`, including checkpoint,
durable restore, `Envelope<Order>` schema identity, MAP results, reducer result,
and final wait resume. The positive source passes `vjfmt --check`, the exact
native `vjls` corpus passes `1/1`, and the focused parity inventory,
evidence-index checker, and whitespace gate also pass. Recursive and imported
generic-schema snapshot variants remain separate owners. No independent
invalid fixture exists for this owner.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceSnapshotGenericSchemaExternal.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/infrastructure/source/native_host.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceSnapshotGenericSchemaExternal.vj` PASS | No independent invalid fixture for this owner; recursive/imported variants remain separate | positive source PASS | positive: 1 case passed |

B704 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: recursive-schema external MAP/reduce snapshot

The canonical recursive-schema external MAP/reduce snapshot owner was
revalidated as one focused macOS arm64 batch. The source-backed durable VM
target passed with an independent `12/12` build summary. The generated-native
source host path passed against
`workflowMapReduceSnapshotRecursiveSchemaExternal.vj`, including checkpoint,
durable restore, recursive `Tree<int>` schema identity, MAP results, reducer
result, and final wait resume. The positive source passes `vjfmt --check`, the
exact native `vjls` corpus passes `1/1`, and the focused parity inventory,
evidence-index checker, and whitespace gate also pass. The imported recursive
variant remains a separate owner. No independent invalid fixture exists for
this owner.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceSnapshotRecursiveSchemaExternal.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/infrastructure/source/native_host.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceSnapshotRecursiveSchemaExternal.vj` PASS | No independent invalid fixture for this owner; imported recursive variant remains separate | positive source PASS | positive: 1 case passed |

B705 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: imported recursive-schema external MAP/reduce snapshot

The canonical imported recursive-schema external MAP/reduce snapshot owner
was revalidated as one focused macOS arm64 batch. The source-backed durable VM
target passed with an independent `12/12` build summary. The generated-native
source host path passed against
`workflowMapReduceSnapshotImportedRecursiveSchemaExternal.vj`, including the
imported `Tree<int>` schema identity, MAP/reduce checkpoint, durable restore,
recovered values, and final wait resume. The positive source passes
`vjfmt --check`, the exact native `vjls` corpus passes `1/1`, and the focused
parity inventory, evidence-index checker, and whitespace gate also pass. No
independent invalid fixture exists for this owner.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceSnapshotImportedRecursiveSchemaExternal.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/infrastructure/source/native_host.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceSnapshotImportedRecursiveSchemaExternal.vj` PASS | No independent invalid fixture for this owner | positive source PASS | positive: 1 case passed |

B706 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: imported generic-schema external MAP/reduce snapshot

The canonical imported generic-schema external MAP/reduce snapshot owner was
revalidated as one focused macOS arm64 batch. The source-backed durable VM
target passed with an independent `12/12` build summary. The generated-native
source host path passed against
`workflowMapReduceSnapshotImportedGenericSchemaExternal.vj`, including the
imported `Envelope<Order>` schema identity, MAP/reduce checkpoint, durable
restore, recovered values, and final wait resume. The positive source passes
`vjfmt --check`, the exact native `vjls` corpus passes `1/1`, and the focused
parity inventory, evidence-index checker, and whitespace gate also pass. No
independent invalid fixture exists for this owner.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceSnapshotImportedGenericSchemaExternal.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS | `bash scripts/workflow/tests/infrastructure/source/native_host.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceSnapshotImportedGenericSchemaExternal.vj` PASS | No independent invalid fixture for this owner | positive source PASS | positive: 1 case passed |

B707 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: structured MAP/reduce result sinks

The canonical structured MAP/reduce result-sink owner was revalidated as one
focused macOS arm64 batch. The source-backed VM target passed with an
independent `12/12` build summary and asserts object, named `Payload`, generic
`Envelope<Order>`, and recursive `Tree<int>` reduce results through both
`output` and `publish` sinks. The generated-native projection host passed the
same positive fixture. The paired invalid source is rejected before native
object publication with `Struct 'Payload' has no member or method 'missing'`
and a nonzero build status. Formatter passed for both files, the native `vjls`
corpus passed `2/2`, and the focused parity inventory, evidence-index checker,
and whitespace gate also pass.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceStructuredResultSinks.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS; exact output/publish assertions included | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceStructuredResultSinks.vj` PASS | `workflowMapReduceStructuredResultSinksInvalid.vj` rejected during analysis; native build status `1` | positive + invalid PASS | positive + invalid: `2/2` passed |

B708 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: structured MAP/reduce artifact sinks

The canonical structured MAP/reduce artifact-sink owner was revalidated as
one focused macOS arm64 batch. The source-backed VM target passed with an
independent `12/12` build summary and covers object, named, generic,
recursive, imported, and alias structured reduce results through artifact
sinks. The generated-native projection host passed the same positive fixture.
The paired invalid source is rejected before native object publication with
`Struct 'Payload' has no member or method 'missing'` and a nonzero build
status. Formatter passed for both files, the native `vjls` corpus passed
`2/2`, and the focused parity inventory, evidence-index checker, and
whitespace gate also pass.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceStructuredResultArtifactSinks.vj` | `zig build test-workflow-source-vm-fanout-durable --summary all` (`12/12`) PASS; exact artifact assertions included | `bash scripts/workflow/tests/data/object/result_projection.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceStructuredResultArtifactSinks.vj` PASS | `workflowMapReduceStructuredResultArtifactSinksInvalid.vj` rejected during analysis; native build status `1` | positive + invalid PASS | positive + invalid: `2/2` passed |

B709 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Bounded owner closure: input-backed local MAP/reduce

The canonical input-backed local MAP/reduce owner was revalidated as one
focused macOS arm64 batch. The source-backed VM host target passed with an
independent `12/12` build summary, and the generated-native source host passed
against `workflowMapReduceInput.vj`, covering typed input resolution, local
MAP, local reduce, and local consumption. The positive source passes
`vjfmt --check`. The repository has no matching invalid fixture under
`tests/workflow`; the actual paired invalid exists under the native LSP corpus
and was compiled directly, rejected during analysis with `Argument 2 type
mismatch: expected bool, got int`, and returned native build status `1`.
The native `vjls` corpus passed `2/2`, and the focused parity inventory,
evidence-index checker, and whitespace gate also pass.

| Fixture/owner | VM source host | Generated native host | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- | --- |
| `workflowMapReduceInput.vj` | `zig build test-workflow-source-vm-host --summary all` (`12/12`) PASS; input/MAP/reduce host path included | `bash scripts/workflow/tests/infrastructure/source/native_host.sh $VJ_ARTIFACT_ROOT/bin/vj tests/workflow/workflowMapReduceInput.vj` PASS | `tests/lsp/corpus/workflowMapReduceInputInvalid.vj` rejected during analysis; native build status `1`; no workflow-source invalid file exists | positive source PASS | positive + invalid: `2/2` passed |

B710 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

## Negative-only owner closure: reduce over non-MAP collection

The `workflowReduceNonMapCollection.vj` owner was closed as an intentional
negative-only boundary. A `reduce` over a directly declared input collection
is rejected during semantic analysis because the reducer parameters and result
must match a MAP element type; no Workflow IR or native object is published.
The native build exited with status `1`, the formatter passed, the exact
native `vjls` corpus passed `1/1`, and the focused parity inventory,
evidence-index checker, and whitespace gate also pass. VM/native terminal
execution is not applicable because successful lowering is the forbidden
outcome.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowReduceNonMapCollection.vj` | N/A by negative-only contract; no object was published | semantic rejection: `Workflow reduce reducer parameters and result must match the MAP element type`; native build status `1` | source PASS | `1/1` passed |

B711 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B712 — `[any]` map host-input owner revalidation

The canonical `workflowMapWithAnyArrayInput.vj` owner was revalidated on
macOS arm64. Native object emission succeeded for the exact map fixture, and
the generic source-native host executed the generated map program to
`SUCCEEDED`. The source formatter passed and the exact positive native `vjls`
case passed. The shared source-backed typed-array VM target and the builtin
array matrix VM/native host gates also passed, covering `[any]` materialization
and the neighboring element-specific array contracts. The shared negative
matrix fixture was rejected during semantic analysis before native object
publication (status `1`), and its native `vjls` case passed. This is a
revalidation of the existing `[any]` map input contract; no implementation
change was required.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithAnyArrayInput.vj` | exact native object + source-native host PASS; typed-array VM `12/12`; builtin-array VM/native matrix PASS | shared `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` semantic rejection before native publication, status `1` | source PASS | positive owner and shared negative: `2/2` passed |

B712 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B713 — `[int]` map host-input owner revalidation

The canonical `workflowMapWithIntArrayInput.vj` owner was revalidated on
macOS arm64. Exact native object emission, source-native host execution, the
source formatter, and the exact positive native `vjls` case all passed. The
typed-array VM target and builtin-array matrix VM/native host gates passed as
the shared execution proof for element-specific array materialization. The
shared builtin-array negative boundary remained rejected before native
publication, and its native `vjls` case passed. This closes the `[int]` map
host-input owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithIntArrayInput.vj` | exact native object + source-native host PASS; typed-array VM `12/12`; builtin-array VM/native matrix PASS | shared `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` remains rejected before native publication | source PASS | positive owner and shared negative: `2/2` passed |

B713 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B714 — `[float]` map host-input owner revalidation

The canonical `workflowMapWithFloatArrayInput.vj` owner was revalidated on
macOS arm64. Exact native object emission, source-native host execution, the
source formatter, and the exact positive native `vjls` case all passed. The
builtin-array VM/native matrix passed as the shared execution proof for
floating-point array materialization. The shared builtin-array negative
boundary remained rejected before native publication, and its native `vjls`
case passed. This closes the `[float]` map host-input owner without changing
implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithFloatArrayInput.vj` | exact native object + source-native host PASS; builtin-array VM/native matrix PASS | shared `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` remains rejected before native publication | source PASS | positive owner and shared negative: `2/2` passed |

B714 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B715 — `[bool]` map host-input owner revalidation

The canonical `workflowMapWithBoolArrayInput.vj` owner was revalidated on
macOS arm64. Exact native object emission, source-native host execution, the
source formatter, and the exact positive native `vjls` case all passed. The
builtin-array VM/native matrix passed as the shared execution proof for
boolean array materialization. The shared builtin-array negative boundary
remained rejected before native publication, and its native `vjls` case
passed. This closes the `[bool]` map host-input owner without changing
implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithBoolArrayInput.vj` | exact native object + source-native host PASS; builtin-array VM/native matrix PASS | shared `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` remains rejected before native publication | source PASS | positive owner and shared negative: `2/2` passed |

B715 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B716 — `[string]` map host-input owner revalidation

The canonical `workflowMapWithStringArrayInput.vj` owner was revalidated on
macOS arm64. Exact native object emission, source-native host execution, the
source formatter, and the exact positive native `vjls` case all passed. The
builtin-array VM/native matrix passed as the shared execution proof for
string-array materialization. The shared builtin-array negative boundary
remained rejected before native publication, and its native `vjls` case
passed. This closes the `[string]` map host-input owner without changing
implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithStringArrayInput.vj` | exact native object + source-native host PASS; builtin-array VM/native matrix PASS | shared `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` remains rejected before native publication | source PASS | positive owner and shared negative: `2/2` passed |

B716 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B717 — `[object]` map host-input owner revalidation

The canonical `workflowMapWithObjectArrayInput.vj` owner was revalidated on
macOS arm64. Exact native object emission, source-native host execution, the
source formatter, and the exact positive native `vjls` case all passed. The
builtin-array VM/native matrix passed as the shared execution proof for
object-array materialization. The shared builtin-array negative boundary
remained rejected before native publication, and its native `vjls` case
passed. This closes the `[object]` map host-input owner without changing
implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithObjectArrayInput.vj` | exact native object + source-native host PASS; builtin-array VM/native matrix PASS | shared `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` remains rejected before native publication | source PASS | positive owner and shared negative: `2/2` passed |

B717 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B718 — nested `[int]` map host-input owner revalidation

The canonical `workflowMapWithNestedIntArrayInput.vj` owner was revalidated on
macOS arm64. Exact native object emission, source-native host execution, the
source formatter, and the exact positive native `vjls` case all passed. The
builtin-array VM/native matrix passed as the shared execution proof for nested
integer-array materialization. The shared builtin-array negative boundary
remained rejected before native publication, and its native `vjls` case
passed. This closes the nested `[int]` map host-input owner without changing
implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithNestedIntArrayInput.vj` | exact native object + source-native host PASS; builtin-array VM/native matrix PASS | shared `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` remains rejected before native publication | source PASS | positive owner and shared negative: `2/2` passed |

B718 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B719 — nested `[float]` map host-input owner revalidation

The canonical `workflowMapWithNestedFloatArrayInput.vj` owner was revalidated
on macOS arm64. Exact native object emission, source-native host execution,
the source formatter, and the exact positive native `vjls` case all passed.
The builtin-array VM/native matrix passed as the shared execution proof for
nested floating-point array materialization. The shared builtin-array negative
boundary remained rejected before native publication, and its native `vjls`
case passed. This closes the nested `[float]` map host-input owner without
changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithNestedFloatArrayInput.vj` | exact native object + source-native host PASS; builtin-array VM/native matrix PASS | shared `workflowBuiltinArrayActivityArgumentMatrixInvalid.vj` remains rejected before native publication | source PASS | positive owner and shared negative: `2/2` passed |

B719 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B720 — scalar `string` map input owner revalidation

The canonical `workflowMapWithString.vj` owner was revalidated on macOS arm64.
Exact native object emission, source-native host execution, the focused
source-backed VM host target (`12/12`), the source formatter, and the exact
positive native `vjls` case all passed. The related scalar MAP/reduce negative
boundary was rejected during semantic analysis before native publication
(status `1`), and its native `vjls` case passed. This closes the scalar
`string` map input owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithString.vj` | exact native object + source-native host PASS; source VM host `12/12` PASS | `workflowMapReduceScalarsInvalid.vj` rejected before native publication, status `1` | source PASS | positive owner and related negative: `2/2` passed |

B720 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B721 — scalar `string` input-bound map owner revalidation

The canonical `workflowMapWithStringInput.vj` owner was revalidated on macOS
arm64. Exact native object emission, source-native host execution, the
focused source-backed VM host target (`12/12`), the source formatter, and the
exact positive native `vjls` case all passed. No dedicated invalid workflow
source exists for this owner; the source and native LSP roots were checked
before recording that boundary. This closes the scalar `string` input-bound
map owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapWithStringInput.vj` | exact native object + source-native host PASS; source VM host `12/12` PASS | N/A: no matching invalid workflow-source fixture exists for this owner | source PASS | positive: `1/1` passed |

B721 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B722 — MAP aggregate-result binding owner revalidation

The canonical `workflowMapAggregateResultBindings.vj` owner was revalidated
on macOS arm64. Exact native object emission, source-native host execution,
the focused source-backed VM host target (`12/12`), the source formatter, and
the exact positive native `vjls` case all passed. The paired native-LSP
negative fixture was rejected during semantic analysis before native
publication (status `1`), with its expected argument type diagnostic, and its
native `vjls` case passed. This closes the MAP aggregate-result binding owner
without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapAggregateResultBindings.vj` | exact native object + source-native host PASS; source VM host `12/12` PASS | `tests/lsp/corpus/workflowMapAggregateResultBindingsInvalid.vj` rejected before native publication, status `1` | source PASS | positive + negative: `2/2` passed |

B722 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B723 — imported MAP aggregate dynamic projection owner revalidation

The canonical `workflowMapAggregateResultImportedDynamicProjection.vj` owner
was revalidated on macOS arm64. The exact imported map-result native host
passed, the focused source-backed VM target passed (`12/12`), and the source
formatter passed. Positive and negative native `vjls` cases passed (`2/2`).
The paired invalid fixture was also compiled through the native CLI and was
rejected before publication with `Array index must be integer` (status `1`).
This closes the imported MAP aggregate dynamic projection owner without
changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapAggregateResultImportedDynamicProjection.vj` | imported native projection host PASS; imported generic-schema dynamic-result VM `12/12` PASS | paired invalid fixture rejected before native publication, status `1` | source PASS | positive + negative: `2/2` passed |

B723 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B724 — imported MAP aggregate mixed projection owner revalidation

The canonical `workflowMapAggregateResultImportedMixedDynamicProjection.vj`
owner was revalidated on macOS arm64. The imported map-result native host
passed with the imported bindings, and the focused source-backed mixed
projection VM target passed. The source formatter passed, and positive and
negative native `vjls` cases passed (`2/2`). The paired invalid workflow
fixture was rejected before native publication with `Array index must be
integer` (status `1`). The local mixed-projection host script was not used for
this imported owner because it asserts local binding names; the existing
import-aware host is the applicable native gate. No implementation change was
required.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapAggregateResultImportedMixedDynamicProjection.vj` | imported native projection host PASS; mixed-projection VM PASS | paired invalid fixture rejected before native publication, status `1` | source PASS | positive + negative: `2/2` passed |

B724 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B725 — structured MAP result sink owner revalidation

The canonical `workflowMapAggregateResultStructuredSinks.vj` owner was
revalidated on macOS arm64. The existing structured map-result native host
passed, and the focused source-backed map dynamic-projection VM target passed
(`12/12`). The source formatter passed, and positive and negative native
`vjls` cases passed (`2/2`). The paired invalid fixture was rejected before
native publication with `Array index must be integer` (status `1`). This
closes the structured MAP result sink owner without changing implementation
code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapAggregateResultStructuredSinks.vj` | structured map-result native host PASS; map dynamic-projection VM `12/12` PASS | paired invalid fixture rejected before native publication, status `1` | source PASS | positive + negative: `2/2` passed |

B725 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B726 — MAP projection Activity-argument owner revalidation

The canonical `workflowMapAggregateResultProjectionActivityArguments.vj`
owner was revalidated on macOS arm64. The structured map-result native host
passed, and the focused source-backed projection-Activity-arguments VM target
passed (`12/12`). The source formatter passed, and positive and negative
native `vjls` cases passed (`2/2`). The paired invalid fixture was rejected
before native publication with `Array index must be integer` (status `1`).
This closes the MAP projection Activity-argument owner without changing
implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapAggregateResultProjectionActivityArguments.vj` | map-result projection native host PASS; projection-Activity-arguments VM `12/12` PASS | paired invalid fixture rejected before native publication, status `1` | source PASS | positive + negative: `2/2` passed |

B726 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B727 — imported object/alias MAP aggregate sink owner revalidation

The canonical `workflowMapAggregateResultImportedObjectAliasSinks.vj` owner
was revalidated on macOS arm64. The structured map-result native host passed,
and the focused source-backed durable fan-out VM target passed (`12/12`). The
source formatter passed, and positive and negative native `vjls` cases passed
(`2/2`). The paired invalid fixture was rejected before native publication
with the expected undefined-selector and integer-index diagnostics (status
`1`). This closes the imported object/alias MAP aggregate sink owner without
changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapAggregateResultImportedObjectAliasSinks.vj` | structured map-result native host PASS; durable fan-out VM `12/12` PASS | paired invalid fixture rejected before native publication, status `1` | source PASS | positive + negative: `2/2` passed |

B727 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B728 — imported nullable MAP result Activity-argument owner revalidation

The canonical `workflowMapAggregateResultImportedNullableActivityArguments.vj`
owner was revalidated on macOS arm64. The dedicated imported-nullable map
native host passed, and the focused source-backed VM target passed (`12/12`).
The source formatter passed, and positive and negative native `vjls` cases
passed (`2/2`). The paired invalid fixture was rejected before native
publication during workflow lowering (status `1`). This closes the imported
nullable MAP result Activity-argument owner without changing implementation
code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapAggregateResultImportedNullableActivityArguments.vj` | imported-nullable map Activity-argument native host PASS; VM `12/12` PASS | paired invalid fixture rejected during lowering, status `1` | source PASS | positive + negative: `2/2` passed |

B728 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B729 — nullable MAP result Activity-argument owner revalidation

The canonical `workflowMapAggregateResultNullableActivityArguments.vj` owner
was revalidated on macOS arm64. The dedicated nullable map native host passed,
and the focused source-backed VM target passed (`12/12`). The source
formatter passed, and positive and negative native `vjls` cases passed
(`2/2`). The paired invalid fixture was rejected before native publication
during workflow lowering (status `1`); the native host also retained its
non-nullable map-result rejection check. This closes the nullable MAP result
Activity-argument owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowMapAggregateResultNullableActivityArguments.vj` | nullable map Activity-argument native host PASS; VM `12/12` PASS | paired invalid fixture rejected during lowering, status `1` | source PASS | positive + negative: `2/2` passed |

B729 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B730 — imported generic schema runtime result-sink owner revalidation

The canonical `workflowImportedGenericSchemaResultSinks.vj` owner was
revalidated on macOS arm64. The dedicated imported-schema native
output/publish/artifact host passed, and the focused source-backed VM target
passed (`12/12`). The source formatter and the exact positive native `vjls`
case passed. No matching invalid workflow-source or native-LSP negative
fixture exists for this positive owner; that boundary is recorded as N/A
rather than inferred. This closes the imported generic schema runtime
result-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowImportedGenericSchemaResultSinks.vj` | imported-schema result-sink native host PASS; source VM `12/12` PASS | N/A: no matching invalid fixture exists | source PASS | positive: `1/1` passed |

B730 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B731 — dynamic aggregate equality Activity-argument owner revalidation

The canonical `workflowDynamicAggregateEqualityActivityArgument.vj` owner was
revalidated on macOS arm64. The focused generated-native host resolved both
dynamic selectors, materialized the equality result as a boolean, and invoked
the external `consume` Activity successfully. The source-backed VM host target
passed (`12/12`), the native object/link/host gate passed, the source and
matching native-vjls fixture passed `vjfmt --check`, and the exact native LSP
case passed (`1/1`). No matching invalid workflow-source or native-LSP negative
fixture exists for this positive owner; that boundary is recorded as N/A rather
than inferred. This closes the external Activity-argument owner without
changing implementation code. The separate local-Activity fixture uses a
different execution contract and is not counted by this owner.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityActivityArgument.vj` | source VM `12/12` PASS; focused generated-native external Activity host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B731 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B732 — dynamic aggregate inequality Activity-argument owner revalidation

The canonical `workflowDynamicAggregateInequalityActivityArgument.vj` owner
was revalidated on macOS arm64. The focused generated-native host resolved both
dynamic selectors, materialized the inequality result as a boolean, and invoked
the external `consume` Activity successfully. The source-backed VM host target
passed (`12/12`), the native object/link/host gate passed with the inequality
binding, the source and matching native-vjls fixture passed `vjfmt --check`, and
the exact native LSP case passed (`1/1`). No matching invalid workflow-source or
native-LSP negative fixture exists for this positive owner; that boundary is
recorded as N/A rather than inferred. This closes the external
Activity-argument inequality owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityActivityArgument.vj` | source VM `12/12` PASS; focused generated-native external Activity host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B732 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B733 — dynamic aggregate equality `with` Activity owner revalidation

The canonical `workflowDynamicAggregateEqualityWithActivity.vj` owner was
revalidated on macOS arm64. The generated-native host evaluated the two dynamic
aggregate results and passed the boolean equality value through the explicit
`with` Activity-argument path. The source-backed VM host target passed
(`12/12`), the native object/link/host gate passed, the source and matching
native-vjls fixture passed `vjfmt --check`, and the exact native LSP case passed
(`1/1`). No matching invalid workflow-source or native-LSP negative fixture
exists for this positive owner; that boundary is recorded as N/A rather than
inferred. This closes the equality `with` Activity owner without changing
implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityWithActivity.vj` | source VM `12/12` PASS; focused generated-native `with` Activity host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B733 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B734 — dynamic aggregate inequality `with` Activity owner revalidation

The canonical `workflowDynamicAggregateInequalityWithActivity.vj` owner was
revalidated on macOS arm64. The generated-native host evaluated the two dynamic
aggregate results and passed the boolean inequality value through the explicit
`with` Activity-argument path. The source-backed VM host target passed
(`12/12`), the native object/link/host gate passed with the inequality binding,
the source and matching native-vjls fixture passed `vjfmt --check`, and the
exact native LSP case passed (`1/1`). No matching invalid workflow-source or
native-LSP negative fixture exists for this positive owner; that boundary is
recorded as N/A rather than inferred. This closes the inequality `with`
Activity owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityWithActivity.vj` | source VM `12/12` PASS; focused generated-native `with` Activity host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B734 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B735 — dynamic aggregate equality output-sink owner revalidation

The canonical `workflowDynamicAggregateEqualityOutput.vj` owner was
revalidated on macOS arm64. The generated-native output host received the
boolean equality result from the two dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native output host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the equality
output-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityOutput.vj` | source VM `12/12` PASS; focused generated-native output host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B735 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B736 — dynamic aggregate equality publish-sink owner revalidation

The canonical `workflowDynamicAggregateEqualityPublish.vj` owner was
revalidated on macOS arm64. The generated-native publish host received the
boolean equality result from the two dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native publish host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the equality
publish-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityPublish.vj` | source VM `12/12` PASS; focused generated-native publish host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B736 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B737 — dynamic aggregate equality artifact-sink owner revalidation

The canonical `workflowDynamicAggregateEqualityArtifact.vj` owner was
revalidated on macOS arm64. The generated-native artifact host received the
boolean equality result from the two dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native artifact host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the equality
artifact-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateEqualityArtifact.vj` | source VM `12/12` PASS; focused generated-native artifact host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B737 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B738 — dynamic aggregate inequality output-sink owner revalidation

The canonical `workflowDynamicAggregateInequalityOutput.vj` owner was
revalidated on macOS arm64. The generated-native output host received the
boolean inequality result from the two dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native output host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the
inequality output-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityOutput.vj` | source VM `12/12` PASS; focused generated-native output host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B738 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B739 — dynamic aggregate inequality publish-sink owner revalidation

The canonical `workflowDynamicAggregateInequalityPublish.vj` owner was
revalidated on macOS arm64. The generated-native publish host received the
boolean inequality result from the two dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native publish host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the
inequality publish-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityPublish.vj` | source VM `12/12` PASS; focused generated-native publish host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B739 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B740 — dynamic aggregate inequality artifact-sink owner revalidation

The canonical `workflowDynamicAggregateInequalityArtifact.vj` owner was
revalidated on macOS arm64. The generated-native artifact host received the
boolean inequality result from the two dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native artifact host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the
inequality artifact-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateInequalityArtifact.vj` | source VM `12/12` PASS; focused generated-native artifact host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B740 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B741 — dynamic aggregate ternary output-sink owner revalidation

The canonical `workflowDynamicAggregateTernaryOutput.vj` owner was
revalidated on macOS arm64. The generated-native output host received the
selected boolean ternary result built from dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native output host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the ternary
output-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryOutput.vj` | source VM `12/12` PASS; focused generated-native output host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B741 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B742 — dynamic aggregate ternary publish-sink owner revalidation

The canonical `workflowDynamicAggregateTernaryPublish.vj` owner was
revalidated on macOS arm64. The generated-native publish host received the
selected boolean ternary result built from dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native publish host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the ternary
publish-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryPublish.vj` | source VM `12/12` PASS; focused generated-native publish host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B742 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B743 — dynamic aggregate ternary artifact-sink owner revalidation

The canonical `workflowDynamicAggregateTernaryArtifact.vj` owner was
revalidated on macOS arm64. The generated-native artifact host received the
selected boolean ternary result built from dynamic aggregate projections. The
source-backed VM host target passed (`12/12`), the focused native artifact host
gate passed, the source and matching native-vjls fixture passed `vjfmt
--check`, and the exact native LSP case passed (`1/1`). No matching invalid
workflow-source or native-LSP negative fixture exists for this positive owner;
that boundary is recorded as N/A rather than inferred. This closes the ternary
artifact-sink owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryArtifact.vj` | source VM `12/12` PASS; focused generated-native artifact host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B743 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B744 — dynamic aggregate ternary `with` Activity owner revalidation

The canonical `workflowDynamicAggregateTernaryWithActivity.vj` owner was
revalidated on macOS arm64. The generated-native host evaluated the dynamic
aggregate ternary expression and passed the selected boolean through the
explicit `with` Activity-argument path. The source-backed VM host target
passed (`12/12`), the focused native `with` Activity host gate passed, the
source and matching native-vjls fixture passed `vjfmt --check`, and the exact
native LSP case passed (`1/1`). No matching invalid workflow-source or
native-LSP negative fixture exists for this positive owner; that boundary is
recorded as N/A rather than inferred. This closes the ternary `with` Activity
owner without changing implementation code.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryWithActivity.vj` | source VM `12/12` PASS; focused generated-native `with` Activity host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B744 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B745 — dynamic aggregate ternary local Activity owner revalidation

The canonical local Activity fixture
`workflowDynamicAggregateTernaryWithActivityLocal.vj` was revalidated on macOS
arm64 after fixing the native boxed-`any` expression path. Explicit `any`
parameters now retain their IR dynamic ABI through interpolation, and native
stringification serializes JSON values through the canonical JSON value
stringifier. The focused native host and source-backed VM both produced
`workflow-with={"value":41}`; the source VM/native host target gate passed
(`12/12`), the local native host script passed, `vjfmt --check` passed, the
matching positive native-vjls case passed, and the parity/evidence inventories
passed. No matching invalid workflow-source or native-LSP negative fixture
exists for this positive owner; that boundary is recorded as N/A rather than
inferred.

| Fixture/owner | VM/native terminal execution | Negative lowering | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicAggregateTernaryWithActivityLocal.vj` | source VM `12/12` PASS; focused generated-native local Activity host PASS; both output `workflow-with={"value":41}` | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B745 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B746 — float division-by-zero output negative owner revalidation

The negative-only owner `workflowFloatDivisionByZeroOutputInvalid.vj` was
revalidated on macOS arm64. Native workflow object emission succeeds, while
VM execution fails at the required runtime boundary with the canonical
divide-by-zero diagnostic; the dedicated negative script passed. The source
fixture passed `vjfmt --check`, and the focused parity and evidence inventories
passed. There is no matching native-vjls fixture for this source-only negative
owner, so editor evidence is recorded as N/A rather than inferred.

| Fixture/owner | VM/native terminal execution | Negative lowering/runtime | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatDivisionByZeroOutputInvalid.vj` | native object emission PASS; VM runtime rejection PASS | runtime divide-by-zero rejection with canonical diagnostic; dedicated script PASS | source PASS | N/A: no matching fixture |

B746 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B747 — float modulo-by-zero Activity-boundary owner revalidation

The runtime-negative owner `workflowFloatModuloByZero.vj` was revalidated on
macOS arm64. Native object emission succeeded, and the dedicated native host
confirmed that the generated evaluator fails with the canonical
divide-by-zero status before invoking the external Activity. VM execution
failed at the same runtime boundary. The source and matching native-vjls
fixture passed their focused formatter/LSP checks, and the parity/evidence
inventories passed.

| Fixture/owner | VM/native terminal execution | Negative lowering/runtime | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowFloatModuloByZero.vj` | VM runtime rejection PASS; native object emission and host runtime rejection PASS; Activity invocation count remained zero | canonical `VJ_RESULT_DIVIDE_BY_ZERO` runtime failure before Activity dispatch | source + LSP PASS | positive: `1/1` passed |

B747 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B748 — integer division-by-zero Activity-boundary owner revalidation

The runtime-negative owner `workflowBinaryDivisionByZero.vj` was revalidated
on macOS arm64. Native object emission succeeded, and the dedicated native
host confirmed that the integer evaluator fails with the canonical
divide-by-zero status before invoking the external Activity. VM execution
failed at the same boundary. The source and matching native-vjls fixture
passed their focused formatter/LSP checks, and the parity/evidence inventories
passed.

| Fixture/owner | VM/native terminal execution | Negative lowering/runtime | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowBinaryDivisionByZero.vj` | VM runtime rejection PASS; native object emission and host runtime rejection PASS; Activity invocation count remained zero | canonical `VJ_RESULT_DIVIDE_BY_ZERO` runtime failure before Activity dispatch | source + LSP PASS | positive: `1/1` passed |

B748 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B749 — dynamic object-member data-flow owner revalidation

The canonical `workflowDynamicObjectMember.vj` owner was revalidated on
macOS arm64. The source-backed VM host target passed independently (`12/12`),
and the generated native host passed object emission, linking, input
materialization, Activity delivery, and the `output`/`publish` sinks. The
source and matching native-vjls fixture passed focused formatter/LSP checks;
the parity and evidence inventories also passed. No implementation change was
required for this evidence-only closure.

| Fixture/owner | VM/native terminal execution | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicObjectMember.vj` | source VM host `12/12` PASS; generated-native host PASS | no independent invalid owner in this slice | source + LSP PASS | positive: `1/1` passed |

B749 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B750 — dynamic object-key data-flow owner revalidation

The canonical `workflowDynamicObjectKey.vj` owner was revalidated on macOS
arm64. The source-backed VM host target passed independently (`12/12`), and
the generated native host passed object emission, dynamic string-key input
materialization, Activity delivery, and the `output`/`publish` sinks. The
incompatible key boundary was covered by the matching invalid native-vjls
fixture. Source and both native-vjls fixtures passed focused formatter checks;
the exact native-vjls pair passed (`2/2`), and the parity/evidence inventories
passed. No implementation change was required for this evidence-only closure.

| Fixture/owner | VM/native terminal execution | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicObjectKey.vj` | source VM host `12/12` PASS; generated-native host PASS | matching invalid key fixture rejected by native-vjls boundary | source + positive/negative LSP PASS | positive + invalid: `2/2` passed |

B750 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B751 — mixed numeric ternary Activity argument owner revalidation

The canonical `workflowTernaryExpression.vj` owner was revalidated on macOS
arm64. The source lowering target passed (`12/12`), the source-backed VM host
target passed (`12/12`), and the generated native object was linked and
executed through the native host successfully. The native host's shared
`consume` dispatcher had been returning false before reaching its declared
`float` branch; the host now routes integer/JSON aggregate arguments through
that branch only and preserves the existing float/bool dispatch paths. The
native host accepted the promoted `41.0` value from `enabled ? 41 : 7.5`.
Formatter and the exact positive native-vjls case passed. There is no matching
invalid workflow-source or native-LSP negative fixture for this positive owner,
so negative evidence is recorded as N/A rather than inferred.

| Fixture/owner | VM/native terminal execution | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowTernaryExpression.vj` | source VM host `12/12` PASS; generated-native object/host PASS; Activity received `41.0` | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

B751 closes `1/1` previously unclosed M14 owner; the denominator remains the
unchanged `695` source owner groups.

### B752 — dynamic schema result index parity closure

The four previously unclosed dynamic result-index owners were revalidated on
macOS arm64 after bringing the three legacy-layout fixtures to the canonical
formatter output:

| Fixture/owner | VM/native terminal execution | Negative boundary | Formatter | Native vjls |
| --- | --- | --- | --- | --- |
| `workflowDynamicSchemaResultIndex.vj` | source VM multi-index target PASS; generated-native index host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |
| `workflowDynamicSchemaResultIndexes.vj` | source VM multi-index target PASS; generated-native indexes host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |
| `workflowDynamicSchemaResultTripleIndex.vj` | source VM multi-index target PASS; generated-native triple-index host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |
| `workflowDynamicSchemaResultTripleIndexExpression.vj` | source VM multi-index target PASS; generated-native triple-index-expression host PASS | N/A: no matching invalid fixture exists | source + LSP PASS | positive: `1/1` passed |

The source fixtures and their exact native-vjls counterparts now satisfy the
formatter contract. The four owners share the existing dynamic-selector VM
target but each has an independent generated-native object/link/host check;
they are counted once each. This closes `4/4` previously unclosed M14 owners.

## Status boundary

`WF6-M14` evidence is complete. B01–B752 cover the frozen canonical M14
denominator, and the owner audit is `695/695`. The separate user-owned WF6
matrix still needs its status transition recorded before the repository-level
matrix can be reported as closed.

Current quantified closure audit:

```text
M14 frozen owner denominator:          695
Evidence-closed owner groups:         695 / 695 = 100.00%
Owner groups not yet evidence-closed: 0
Source VM targets with exact evidence: 431 / 431 = 100.00%
```

The `431/431` figure is a target-coverage audit only. It does not replace the
695-owner M14 denominator or authorize closing the matrix cell.
