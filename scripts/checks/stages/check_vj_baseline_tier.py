#!/usr/bin/env python3
"""Verify source bytecode reaches the VM-owned control-flow baseline tier."""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "tests/fixtures/baselineTierWorkload.vj"
EXCEPTION_FIXTURE = ROOT / "tests/fixtures/baselineTierSameCallsiteThrow.vj"
GC_FIXTURE = ROOT / "tests/fixtures/baselineTierGcSafepoint.vj"
COMBINED_FIXTURE = ROOT / "tests/fixtures/baselineTierCombinedWorkload.vj"
COLD_START_ROUNDS = 3
COLD_START_ABSOLUTE_BUDGET_MS = 50.0
COLD_START_RELATIVE_BUDGET = 1.0


def matches_function(event: dict[str, object], local_name: str) -> bool:
    recorded = event.get("function")
    return isinstance(recorded, str) and (
        recorded == local_name or recorded.endswith(f"::{local_name}")
    )


def run_source_cold_start(
    binary: Path,
    fixture: Path,
    root: Path,
    run_directory: Path,
    baseline_enabled: bool,
) -> tuple[float, float, float | None]:
    environment = os.environ.copy()
    environment["VJ_RUN_CACHE_DIR"] = str(run_directory / "run-cache")
    environment["VJ_VM_NATIVE_TIER"] = "0"
    environment["VJ_VM_MID_TIER"] = "0"
    environment["VJ_STARTUP_TRACE_FILE"] = str(run_directory / "startup.jsonl")
    environment["VJ_VM_BASELINE_TIER_TRACE_FILE"] = str(run_directory / "tier.jsonl")
    # This helper owns the source cold-start comparison. Do not let the
    # product launcher's adjacent linked image replace source execution here;
    # the artifact path is covered by the separate startup/artifact gates.
    environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
    if baseline_enabled:
        environment.pop("VJ_VM_BASELINE_TIER", None)
    else:
        environment["VJ_VM_BASELINE_TIER"] = "0"
    started = time.perf_counter()
    result = subprocess.run(
        [str(binary), "run", str(fixture)],
        cwd=root,
        env=environment,
        text=True,
        capture_output=True,
        check=False,
    )
    elapsed_ms = (time.perf_counter() - started) * 1000.0
    if result.returncode != 0:
        raise RuntimeError(
            f"source cold-start fixture failed (baseline={baseline_enabled}):\n"
            f"{result.stdout}\n{result.stderr}"
        )
    reported = re.search(r"Total runtime:\s*([0-9.]+)\s*ms", result.stdout)
    if reported is None:
        raise RuntimeError(
            "source cold-start fixture did not report Total runtime:\n"
            f"{result.stdout}"
        )
    tier_trace = run_directory / "tier.jsonl"
    compile_ms = None
    if tier_trace.exists():
        events = [json.loads(line) for line in tier_trace.read_text(encoding="utf-8").splitlines()]
        main_compiles = [
            event.get("compile_ms")
            for event in events
            if event.get("event") == "compiled"
            and matches_function(event, "main")
            and isinstance(event.get("compile_ms"), (int, float))
        ]
        if baseline_enabled and not main_compiles:
            raise RuntimeError(
                "source cold-start fixture did not baseline-compile main:\n"
                f"{events!r}"
            )
        if main_compiles:
            compile_ms = float(main_compiles[0])
    return elapsed_ms, float(reported.group(1)), compile_ms


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        raise RuntimeError("VJ_ARTIFACT_ROOT is required")
    binary = Path(artifact_root) / "bin/vj"

    with tempfile.TemporaryDirectory(prefix="vj-baseline-tier-") as directory:
        temporary = Path(directory)
        trace = temporary / "baseline-tier.jsonl"
        environment = os.environ.copy()
        environment["VJ_RUN_CACHE_DIR"] = str(temporary / "run-cache")
        # The product contract is default-on baseline execution. Remove any
        # inherited override so this gate proves the ordinary `vj run` path,
        # rather than an opt-in diagnostic configuration.
        environment.pop("VJ_VM_BASELINE_TIER", None)
        environment["VJ_VM_NATIVE_TIER"] = "0"
        environment["VJ_VM_MID_TIER"] = "1"
        # This gate measures source-bytecode baseline admission and feedback
        # driven tier-up. The repository also contains adjacent linked images
        # for this fixture, and the product launcher correctly prefers those
        # images by default. Leaving them enabled would make this test observe
        # a prepared artifact instead of the source execution path it owns.
        environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        environment["VJ_VM_BASELINE_TIER_TRACE_FILE"] = str(trace)
        result = subprocess.run(
            [str(binary), "run", str(FIXTURE)],
            cwd=ROOT,
            env=environment,
            text=True,
            capture_output=True,
            check=False,
        )
        if result.returncode != 0:
            raise RuntimeError(
                f"baseline tier fixture failed:\n{result.stdout}\n{result.stderr}"
            )
        if not trace.exists():
            raise RuntimeError("baseline tier trace was not produced")

        events = [json.loads(line) for line in trace.read_text(encoding="utf-8").splitlines()]
        compiled = [event for event in events if event.get("event") == "compiled"]
        scheduled = [event for event in events if event.get("event") == "mid_tier_scheduled"]
        async_compiled = [
            event for event in events if event.get("event") == "mid_tier_compiled_async"
        ]
        # Branch and call functions tier up through invocation feedback. The
        # loop function reaches baseline through its backedge/OSR controller,
        # so it is not required to produce an invocation-driven mid-tier event.
        for function_name in ("branchValue", "callIncrement"):
            if not any(matches_function(event, function_name) for event in scheduled):
                raise RuntimeError(
                    f"{function_name} mid-tier compilation was not scheduled asynchronously: "
                    f"{events!r}"
                )
        # A short-lived process may exit while a queued compilation is still
        # in flight. That is a valid no-wait shutdown boundary. If compilation
        # does complete before exit, it must be reported as async; a synchronous
        # completion event would regress the owner-thread contract.
        synchronous_compiled = [
            event
            for event in events
            if event.get("event") == "mid_tier_compiled"
        ]
        if synchronous_compiled:
            raise RuntimeError(
                "mid-tier compilation regressed to the owner thread: "
                f"{synchronous_compiled!r}"
            )
        increment_compiled = any(
            matches_function(event, "increment")
            and event.get("invocations") == 32
            and isinstance(event.get("code_bytes"), int)
            and event["code_bytes"] > 0
            for event in compiled
        )
        increment_inlined = any(
            matches_function(event, "callIncrement")
            and event.get("event") == "callsite_sampled"
            and isinstance(event.get("target"), str)
            and (event["target"] == "increment" or event["target"].endswith("::increment"))
            and event.get("inlined") is True
            for event in events
        )
        if not increment_compiled and not increment_inlined:
            raise RuntimeError(
                "increment was neither baseline-compiled nor safely inlined: "
                f"{events!r}"
            )

        if not any(
            matches_function(event, "branchValue")
            and event.get("invocations") == 32
            and isinstance(event.get("code_bytes"), int)
            and event["code_bytes"] > 0
            for event in compiled
        ):
            raise RuntimeError(f"branchValue baseline compilation was not observed: {events!r}")
        if not any(
            matches_function(event, "loopValue")
            and (
                event.get("invocations") == 32
                or event.get("backedges") == 32
            )
            and isinstance(event.get("code_bytes"), int)
            and event["code_bytes"] > 0
            for event in compiled
        ):
            raise RuntimeError(f"loopValue baseline compilation was not observed: {events!r}")
        executed = [
            event
            for event in events
            if event.get("event") in ("executed", "osr_executed")
        ]
        for function_name in ("branchValue", "loopValue"):
            if not any(
                matches_function(event, function_name)
                and isinstance(event.get("executions"), int)
                and event["executions"] > 0
                and event.get("bailouts") == 0
                for event in executed
            ):
                raise RuntimeError(
                    f"{function_name} baseline execution was not observed without bailout: "
                    f"{events!r}"
                )
        if increment_compiled and not any(
            matches_function(event, "increment")
            and isinstance(event.get("executions"), int)
            and event["executions"] > 0
            and event.get("bailouts") == 0
            for event in executed
        ):
            raise RuntimeError(
                "compiled increment baseline execution was not observed without bailout: "
                f"{events!r}"
            )
        sampled = [event for event in events if event.get("event") == "sampled"]
        branch_samples = [
            event for event in sampled if matches_function(event, "branchValue")
        ]
        if not branch_samples:
            raise RuntimeError(f"branchValue cumulative tier sample was not observed: {events!r}")
        latest_branch = max(
            branch_samples,
            key=lambda event: int(event.get("executions", 0)),
        )
        for field in (
            "interpreter_bridges",
            "child_executions",
            "call_sites",
            "call_hits",
            "call_misses",
            "activation_plan_hits",
            "forwarded_native_calls",
            "inlined_call_sites",
            "monomorphic_call_sites",
            "polymorphic_call_sites",
        ):
            if not isinstance(latest_branch.get(field), int):
                raise RuntimeError(
                    f"baseline cumulative sample is missing integer {field}: "
                    f"{latest_branch!r}"
                )
        callsite_samples = [
            event
            for event in events
            if event.get("event") == "callsite_sampled"
            and matches_function(event, "callIncrement")
        ]
        if not any(
            isinstance(event.get("target"), str)
            and (
                event["target"] == "increment"
                or event["target"].endswith("::increment")
            )
            and event.get("target_kind") == "function"
            and isinstance(event.get("bytecode_offset"), int)
            and isinstance(event.get("argument_count"), int)
            and event.get("argument_count") == 1
            and isinstance(event.get("hits"), int)
            and isinstance(event.get("misses"), int)
            for event in callsite_samples
        ):
            raise RuntimeError(
                "baseline callsite sample did not identify callIncrement -> increment: "
                f"{callsite_samples!r}"
            )

        exception_trace = temporary / "baseline-tier-exception.jsonl"
        exception_environment = environment.copy()
        # This fixture isolates baseline-to-interpreter exception recovery;
        # mid-tier graph admission is covered by the primary workload gate.
        exception_environment["VJ_VM_MID_TIER"] = "0"
        exception_environment["VJ_VM_BASELINE_TIER_TRACE_FILE"] = str(exception_trace)
        exception_result = subprocess.run(
            [str(binary), "run", str(EXCEPTION_FIXTURE)],
            cwd=ROOT,
            env=exception_environment,
            text=True,
            capture_output=True,
            check=False,
        )
        if exception_result.returncode != 0:
            raise RuntimeError(
                f"baseline exception fixture failed:\n"
                f"{exception_result.stdout}\n{exception_result.stderr}"
            )
        if not exception_trace.exists():
            raise RuntimeError("baseline exception trace was not produced")
        exception_events = [
            json.loads(line)
            for line in exception_trace.read_text(encoding="utf-8").splitlines()
        ]
        if not any(
            matches_function(event, "guardedValue")
            and event.get("event") == "compiled"
            and event.get("invocations") == 32
            and isinstance(event.get("code_bytes"), int)
            and event["code_bytes"] > 0
            for event in exception_events
        ):
            raise RuntimeError(
                "guardedValue baseline compilation was not observed: "
                f"{exception_events!r}"
            )
        if not any(
            matches_function(event, "guardedValue")
            and event.get("event") == "executed"
            and isinstance(event.get("executions"), int)
            and event["executions"] > 0
            and event.get("bailouts") == 0
            for event in exception_events
        ):
            raise RuntimeError(
                "guardedValue baseline execution was not observed without bailout: "
                f"{exception_events!r}"
            )
        if not any(
            matches_function(event, "guardedValue")
            and event.get("event") == "deoptimized"
            and event.get("reason") == "guard_failure_throw"
            for event in exception_events
        ):
            raise RuntimeError(
                "guardedValue same-callsite throw deoptimization was not observed: "
                f"{exception_events!r}"
            )

        gc_trace = temporary / "baseline-tier-gc.jsonl"
        gc_stats = temporary / "baseline-tier-gc-stats.json"
        gc_environment = environment.copy()
        gc_environment["VJ_VM_MID_TIER"] = "0"
        gc_environment["VJ_VM_BASELINE_TIER_TRACE_FILE"] = str(gc_trace)
        gc_environment["VJ_VM_STATS_FILE"] = str(gc_stats)
        gc_result = subprocess.run(
            [str(binary), "run", str(GC_FIXTURE)],
            cwd=ROOT,
            env=gc_environment,
            text=True,
            capture_output=True,
            check=False,
        )
        if gc_result.returncode != 0:
            raise RuntimeError(
                f"baseline GC safepoint fixture failed:\n"
                f"{gc_result.stdout}\n{gc_result.stderr}"
            )
        if not gc_trace.exists() or not gc_stats.exists():
            raise RuntimeError("baseline GC safepoint artifacts were not produced")
        gc_events = [
            json.loads(line) for line in gc_trace.read_text(encoding="utf-8").splitlines()
        ]
        if not any(
            matches_function(event, "allocateInLoop")
            and event.get("event") == "compiled"
            and isinstance(event.get("code_bytes"), int)
            and event["code_bytes"] > 0
            for event in gc_events
        ):
            raise RuntimeError(
                "allocateInLoop baseline compilation was not observed: "
                f"{gc_events!r}"
            )
        if not any(
            matches_function(event, "allocateInLoop")
            and event.get("event") in ("executed", "osr_executed")
            and isinstance(event.get("executions"), int)
            and event["executions"] > 0
            and event.get("bailouts") == 0
            for event in gc_events
        ):
            raise RuntimeError(
                "allocateInLoop baseline execution was not observed without bailout: "
                f"{gc_events!r}"
            )
        gc_snapshot = json.loads(gc_stats.read_text(encoding="utf-8"))
        if not isinstance(gc_snapshot.get("gc_collections"), int) or gc_snapshot["gc_collections"] <= 0:
            raise RuntimeError(
                "baseline loop did not reach a VM GC collection at a safepoint: "
                f"{gc_snapshot!r}"
            )

        combined_trace = temporary / "baseline-tier-combined.jsonl"
        combined_stats = temporary / "baseline-tier-combined-stats.json"
        combined_environment = environment.copy()
        combined_environment["VJ_VM_MID_TIER"] = "0"
        combined_environment["VJ_VM_BASELINE_TIER_TRACE_FILE"] = str(combined_trace)
        combined_environment["VJ_VM_STATS_FILE"] = str(combined_stats)
        combined_result = subprocess.run(
            [str(binary), "run", str(COMBINED_FIXTURE)],
            cwd=ROOT,
            env=combined_environment,
            text=True,
            capture_output=True,
            check=False,
        )
        if combined_result.returncode != 0:
            raise RuntimeError(
                f"combined baseline workload failed:\n"
                f"{combined_result.stdout}\n{combined_result.stderr}"
            )
        if not combined_trace.exists() or not combined_stats.exists():
            raise RuntimeError("combined baseline workload artifacts were not produced")
        combined_events = [
            json.loads(line)
            for line in combined_trace.read_text(encoding="utf-8").splitlines()
        ]
        combined_compiled = [
            event for event in combined_events if event.get("event") == "compiled"
        ]
        combined_executed = [
            event
            for event in combined_events
            if event.get("event") in ("executed", "osr_executed")
        ]
        for function_name in (
            "executeCombined",
            "makeAdder",
            "branchValue",
            "loopValue",
            "guardedValue",
            "allocateInLoop",
        ):
            if not any(matches_function(event, function_name) for event in combined_compiled):
                raise RuntimeError(
                    f"combined workload did not compile {function_name}: "
                    f"{combined_events!r}"
                )
            if not any(
                matches_function(event, function_name)
                and isinstance(event.get("executions"), int)
                and event["executions"] > 0
                and event.get("bailouts") == 0
                for event in combined_executed
            ):
                raise RuntimeError(
                    f"combined workload did not execute {function_name} without bailout: "
                    f"{combined_events!r}"
                )
        if not any(
            isinstance(event.get("function"), str)
            and event["function"].startswith("__lambda_")
            and event.get("event") == "compiled"
            for event in combined_events
        ) or not any(
            isinstance(event.get("function"), str)
            and event["function"].startswith("__lambda_")
            and event.get("event") == "executed"
            and event.get("bailouts") == 0
            for event in combined_events
        ):
            raise RuntimeError(
                "combined workload did not compile and execute its closure body: "
                f"{combined_events!r}"
            )
        if not any(
            matches_function(event, "executeCombined")
            and event.get("event") == "callsite_sampled"
            and event.get("target_kind") == "function"
            and event.get("inlined") is True
            and isinstance(event.get("target"), str)
            and (
                event["target"] == "increment"
                or event["target"].endswith("::increment")
            )
            for event in combined_events
        ):
            raise RuntimeError(
                "combined workload did not record the inlined increment callsite: "
                f"{combined_events!r}"
            )
        if not any(
            matches_function(event, "guardedValue")
            and event.get("event") == "deoptimized"
            and event.get("reason") == "guard_failure_throw"
            for event in combined_events
        ):
            raise RuntimeError(
                "combined workload did not preserve the throwing exception path: "
                f"{combined_events!r}"
            )

        combined_snapshot = json.loads(combined_stats.read_text(encoding="utf-8"))
        if not isinstance(combined_snapshot.get("gc_collections"), int) or combined_snapshot["gc_collections"] <= 0:
            raise RuntimeError(
                "combined workload did not reach a VM GC collection: "
                f"{combined_snapshot!r}"
            )

        cold_start_samples: dict[str, list[float]] = {"baseline_off": [], "baseline_on": []}
        reported_samples: dict[str, list[float]] = {"baseline_off": [], "baseline_on": []}
        baseline_compile_samples: list[float] = []
        for round_index in range(COLD_START_ROUNDS):
            for label, enabled in (("baseline_off", False), ("baseline_on", True)):
                run_directory = temporary / f"cold-start-{round_index}-{label}"
                run_directory.mkdir()
                process_ms, reported_ms, compile_ms = run_source_cold_start(
                    binary, COMBINED_FIXTURE, ROOT, run_directory, enabled
                )
                cold_start_samples[label].append(process_ms)
                reported_samples[label].append(reported_ms)
                if compile_ms is not None:
                    baseline_compile_samples.append(compile_ms)
        off_median_ms = statistics.median(cold_start_samples["baseline_off"])
        on_median_ms = statistics.median(cold_start_samples["baseline_on"])
        allowed_on_median_ms = off_median_ms + max(
            off_median_ms * COLD_START_RELATIVE_BUDGET,
            COLD_START_ABSOLUTE_BUDGET_MS,
        )
        if on_median_ms > allowed_on_median_ms:
            raise RuntimeError(
                "baseline default exceeded the source cold-start budget: "
                f"off_median_ms={off_median_ms:.3f}, on_median_ms={on_median_ms:.3f}, "
                f"allowed_ms={allowed_on_median_ms:.3f}"
            )
        if not baseline_compile_samples:
            raise RuntimeError("source cold-start baseline compilation time was not observed")

    print(
        "verified real source-to-bytecode baseline compilation for linear, branching, loop, "
        "call, closure, same-callsite try/catch deoptimization, GC safepoint, combined workloads, "
        "and source cold-start budget"
    )
    print(
        "source cold-start median ms: "
        f"baseline_off={off_median_ms:.3f}, baseline_on={on_median_ms:.3f}, "
        f"main_compile_median={statistics.median(baseline_compile_samples):.3f}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
