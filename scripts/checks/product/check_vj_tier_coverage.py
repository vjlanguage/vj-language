#!/usr/bin/env python3
"""Audit coordinated execution-tier coverage from an authenticated service run."""

from __future__ import annotations

import argparse
import io
import json
from pathlib import Path
import tarfile
from typing import Any


JSON = dict[str, Any]
REQUIRED_LANES = {"source", "program", "aot"}
REQUIRED_TIERS = ("typedSlot", "baseline", "jit", "trace", "optimized")
def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"tier coverage check: FAIL: {message}")


def profile_schema_at_least(profile_schema: Any, minimum_version: int) -> bool:
    """Select additive profile capabilities by their introducing schema version."""
    prefix = "vj-component-cost/v"
    if not isinstance(profile_schema, str) or not profile_schema.startswith(prefix):
        return False
    version = profile_schema[len(prefix):]
    return version.isdecimal() and int(version) >= minimum_version


def validate_async_resume_owner_attribution(request_events: Any, path: str) -> tuple[list[dict[str, int]], int]:
    require(isinstance(request_events, dict) and
            request_events.get("traceAsyncResumeObservationsReconciliation") == "passed" and
            request_events.get("traceAsyncResumeOwnerAttributionReconciliation") == "passed" and
            request_events.get("traceAsyncResumeOwnerAttributionDrops") == 0,
            f"async-resume tier-owner observations do not reconcile in {path}")
    owner_rows = request_events.get("traceAsyncResumeOwnerObservations")
    require(isinstance(owner_rows, list) and all(isinstance(row, dict) for row in owner_rows),
            f"missing or malformed async-resume tier-owner rows in {path}")
    process_observations = request_events.get("traceAsyncResumeObservations")
    require(type(process_observations) is int and process_observations >= 0,
            f"invalid async-resume process observation count in {path}")
    seen: set[tuple[int, int]] = set()
    owner_total = 0
    for row in owner_rows:
        owner_id = row.get("ownerId")
        function = row.get("function")
        observations = row.get("observations")
        require(type(owner_id) is int and owner_id > 0 and
                type(function) is int and function >= 0 and
                type(observations) is int and observations > 0,
                f"invalid async-resume tier-owner row in {path}")
        pair = (owner_id, function)
        require(pair not in seen, f"duplicate async-resume tier-owner row in {path}")
        seen.add(pair)
        owner_total += observations
    require(owner_total == process_observations,
            f"tier-owner async-resume observations differ from process total in {path}")
    return owner_rows, process_observations


def require_source_program_optimized(
    lane_tier_totals: dict[str, dict[str, dict[str, int]]],
    lane_borrowed_totals: dict[str, dict[str, dict[str, int]]] | None = None,
) -> None:
    """Prevent AOT coverage from masking missing optimized source/program work.

    Borrowed direct-call execution is deliberately reported separately from
    rooted catalog execution because the two paths have different GC/root
    ownership.  It still is real optimized execution and must count for lane
    coverage; folding it into rooted counters would corrupt that ownership
    boundary.
    """
    borrowed_totals = lane_borrowed_totals or {}
    for lane in ("source", "program"):
        rooted = lane_tier_totals.get(lane, {}).get("optimized", {}).get("instructions", 0)
        borrowed = borrowed_totals.get(lane, {}).get("optimized", {}).get("instructions", 0)
        require(type(rooted) is int and rooted >= 0 and
                type(borrowed) is int and borrowed >= 0 and rooted + borrowed > 0,
                f"{lane} lane has no optimized instructions")


def validate_typed_slot_counters(value: JSON, path: str, profile_schema: Any) -> str | None:
    """Keep checked-slice attempts distinct from per-dispatch instruction counts."""
    if not profile_schema_at_least(profile_schema, 30):
        return None
    require(value.get("attemptUnit") == "checked-advance-slice-with-dispatch",
            f"invalid typedSlot attempt unit in {path}")
    instruction_unit = value.get("instructionUnit")
    if profile_schema_at_least(profile_schema, 34):
        require(instruction_unit == "validated-opcode-dispatch",
                f"invalid v34+ typedSlot instruction unit in {path}")
        normalized_unit = "validated-opcode-dispatch"
    else:
        versioned_unit = f"schema-specific-checked-counter:{profile_schema}"
        require(instruction_unit in {
                    "checked-dispatch-steps",
                    "schema-specific-checked-counter",
                    versioned_unit,
                },
                f"invalid legacy typedSlot instruction unit in {path}")
        normalized_unit = versioned_unit
    require(value.get("opcodeAttempts") is None and value.get("completedInstructions") is None and
            value.get("completionUnit") is None,
            f"typedSlot must not infer native opcode attempts or completions in {path}")
    attempts = value.get("attempts")
    instructions = value.get("instructions")
    require(type(attempts) is int and type(instructions) is int and attempts <= instructions,
            f"typedSlot checked-slice attempts exceed dispatch steps in {path}")
    opcode_instructions = value.get("opcodeInstructions")
    require(isinstance(opcode_instructions, dict), f"missing typedSlot opcode counts in {path}")
    opcode_total = 0
    for opcode, count in opcode_instructions.items():
        require(isinstance(opcode, str) and opcode.isascii() and opcode.isdecimal() and
                type(count) is int and count > 0,
                f"invalid typedSlot opcode count in {path}")
        opcode_total += count
    require(opcode_total == instructions,
            f"typedSlot opcode counts do not reconcile with dispatch steps in {path}")
    return normalized_unit


def typed_slot_native_opcode_attempts_by_lane(
    lane_tier_totals: dict[str, dict[str, dict[str, Any]]],
    typed_slot_unit: str | None,
) -> dict[str, JSON]:
    """Compare checked dispatches with native logical-op attempts only."""
    result: dict[str, JSON] = {}
    for lane in sorted(REQUIRED_LANES):
        tiers = lane_tier_totals[lane]
        typed_slot = tiers["typedSlot"].get("instructions")
        native_by_tier = {
            tier: tiers[tier].get("opcodeAttempts")
            for tier in ("baseline", "jit", "optimized", "trace")
        }
        row: JSON = {
            "unit": "logical-vj-opcode-attempt",
            "typedSlotDispatches": typed_slot,
            "nativeOpcodeAttemptsByTier": native_by_tier,
            "status": "computed",
        }
        if typed_slot_unit != "validated-opcode-dispatch" or type(typed_slot) is not int or any(
            type(value) is not int for value in native_by_tier.values()
        ):
            row.update({
                "status": "unknown",
                "reason": "typed-slot dispatch and native opcode-attempt units are not both available",
                "nativeBaselineOpcodeAttempts": None,
                "allNativeOpcodeAttempts": None,
                "typedSlotToBaselineNative": None,
                "typedSlotToAllNative": None,
            })
            result[lane] = row
            continue

        baseline = native_by_tier["baseline"]
        total_native = sum(native_by_tier.values())
        row["nativeBaselineOpcodeAttempts"] = baseline
        row["allNativeOpcodeAttempts"] = total_native
        for key, denominator in (("typedSlotToBaselineNative", baseline),
                                 ("typedSlotToAllNative", total_native)):
            row[key] = ({
                "status": "computed",
                "numerator": typed_slot,
                "denominator": denominator,
                "fraction": f"{typed_slot}/{denominator}",
                "ratioPercent": round(100 * typed_slot / denominator, 6),
            } if denominator else {
                "status": "not-observed",
                "numerator": typed_slot,
                "denominator": 0,
                "fraction": None,
                "ratioPercent": None,
            })
        result[lane] = row
    return result


def validate_candidate_generation_memory(record: JSON, path: str) -> JSON | None:
    """Validate the generation budget high-water and owner-local peak."""
    if not profile_schema_at_least(record.get("profileSchema"), 36):
        return None
    generation = record.get("candidateGeneration")
    require(isinstance(generation, dict), f"missing candidate generation in {path}")
    memory = generation.get("memory")
    require(isinstance(memory, dict), f"missing candidate memory accounting in {path}")
    submitted = generation.get("submitted")
    published = generation.get("published")
    attempts = memory.get("completedAttempts")
    peak = memory.get("peakReservedBytes")
    quota = memory.get("quotaBytes")
    owner_reserved = memory.get("maxOwnerReservedBytesAfterAttempt")
    require(type(submitted) is int and submitted >= 0 and
            type(published) is int and published >= 0 and published <= submitted and
            type(attempts) is int and attempts >= 0 and
            type(peak) is int and peak >= 0 and
            type(quota) is int and quota >= 0,
            f"malformed candidate memory accounting in {path}")
    if profile_schema_at_least(record.get("profileSchema"), 41):
        require(type(owner_reserved) is int and 0 <= owner_reserved <= quota,
                f"malformed post-attempt candidate owner reservation in {path}")
    if profile_schema_at_least(record.get("profileSchema"), 43):
        owner_peak = memory.get("ownerPeakReservedBytes")
        require(type(owner_peak) is int and 0 <= owner_peak <= peak and
                owner_reserved <= owner_peak,
                f"malformed owner-local candidate memory high-water in {path}")
    require((quota > 0 and peak <= quota) or (quota == 0 and peak == 0),
            f"candidate memory high-water exceeds or lacks its quota in {path}")
    require(attempts <= submitted and published <= attempts,
            f"candidate memory completed attempts do not reconcile with submitted work in {path}")
    return memory


def comparable_typed_slot_unit(units: set[str | None]) -> str | None:
    known_units = {unit for unit in units if unit is not None}
    require(len(known_units) <= 1,
            "mixed checked-counter schemas cannot be aggregated across profiles or lanes")
    if None in units:
        return None
    return next(iter(known_units)) if known_units else None


def reconcile_request_trace_attribution(record: JSON, path: str) -> None:
    """Independently reconcile request and unattributed trace events to process totals."""
    if not profile_schema_at_least(record.get("profileSchema"), 32):
        return
    attribution = record.get("requestTierEventAttribution")
    if attribution is None:
        return
    require(isinstance(attribution, dict), f"malformed request trace attribution in {path}")
    entries = attribution.get("entries")
    unattributed = attribution.get("unattributed")
    require(isinstance(entries, list) and isinstance(unattributed, dict),
            f"malformed request trace attribution in {path}")
    evicted = attribution.get("evicted")
    require(not attribution.get("incomplete", False) and
            not attribution.get("evictedAggregateIncomplete", False) and
            (isinstance(evicted, dict) or
             (evicted is None and attribution.get("droppedEntries", 0) == 0)),
            f"incomplete request trace retention in {path}")
    if evicted is not None:
        entries = [*entries, dict(evicted, traceExitReasonsKnown=True)]
    trace = record.get("tiers", {}).get("trace")
    accounting = record.get("tiers", {}).get("accounting")
    require(isinstance(trace, dict) and isinstance(accounting, dict),
            f"missing process trace totals in {path}")

    for event_field, process_field in (
        ("traceAttempts", "attempts"),
        ("traceCompletedInstructions", "completedInstructions"),
        ("traceExits", "exits"),
    ):
        request_total = 0
        for entry in entries:
            require(isinstance(entry, dict) and type(entry.get(event_field)) is int and entry[event_field] >= 0,
                    f"invalid request {event_field} in {path}")
            request_total += entry[event_field]
        unattributed_total = unattributed.get(event_field)
        process_total = trace.get(process_field)
        require(type(unattributed_total) is int and unattributed_total >= 0 and
                type(process_total) is int and process_total >= 0 and
                request_total + unattributed_total == process_total,
                f"request and unattributed {event_field} differ from process totals in {path}")
    require(trace.get("instructions") == trace.get("completedInstructions"),
            f"trace instructions differ from completed trace instructions in {path}")

    process_reasons = accounting.get("traceExitReasons")
    require(isinstance(process_reasons, dict), f"missing process trace exit reasons in {path}")
    combined_reasons: dict[str, int] = {}
    for source in [*entries, unattributed]:
        require(isinstance(source, dict) and source.get("traceExitReasonsKnown") is True,
                f"request trace exit reasons are unknown in {path}")
        reasons = source.get("traceExitReasons")
        require(isinstance(reasons, dict) and
                all(isinstance(reason, str) and reason.isascii() and reason.isdecimal() and
                    type(count) is int and count > 0 for reason, count in reasons.items()),
                f"invalid request trace exit reasons in {path}")
        exits = source.get("traceExits")
        require(type(exits) is int and sum(reasons.values()) == exits,
                f"request trace exit reasons differ from exits in {path}")
        for reason, count in reasons.items():
            combined_reasons[reason] = combined_reasons.get(reason, 0) + count
    require(combined_reasons == process_reasons,
            f"request trace exit reasons differ from process totals in {path}")


def reconcile_async_jit_lifecycle(observation: JSON, lifecycle: JSON, path: str) -> JSON | None:
    """Reconcile request tickets and explicitly ticketless compiler work."""
    if not profile_schema_at_least(observation.get("profileSchema"), 31):
        return None
    attribution = observation.get("asyncJitCompilationAttribution")
    require(isinstance(attribution, dict) and
            attribution.get("incomplete") is False and
            attribution.get("droppedEntries") == 0,
            f"async JIT request attribution is incomplete in {path}")
    entries = attribution.get("entries")
    require(isinstance(entries, list), f"async JIT request entries are missing in {path}")

    ticket_attempts = 0
    ticket_failures = 0
    ticket_submission_failures = 0
    ticket_publications = 0
    ticket_retirements = 0
    for entry in entries:
        require(isinstance(entry, dict), f"malformed async JIT ticket in {path}")
        attempts = entry.get("attempts")
        failures = entry.get("failures")
        categories = entry.get("failureCategories")
        require(type(attempts) is int and attempts >= 0 and
                type(failures) is int and failures >= 0 and isinstance(categories, dict),
                f"malformed async JIT ticket counters in {path}")
        submission_failures = categories.get("submission", 0)
        require(type(submission_failures) is int and 0 <= submission_failures <= failures and
                all(isinstance(name, str) and type(value) is int and value >= 0
                    for name, value in categories.items()) and
                sum(categories.values()) == failures,
                f"async JIT failure categories do not reconcile in {path}")
        ticket_attempts += attempts
        ticket_failures += failures - submission_failures
        ticket_submission_failures += submission_failures
        if entry.get("state") == "published":
            ticket_publications += 1
        if entry.get("state") == "retired" and attempts > 0:
            ticket_retirements += 1

    process_attempts = lifecycle["attempts"]
    process_failures = lifecycle["failures"]
    process_submissions = lifecycle["submissions"]
    process_publications = lifecycle["publications"]
    process_retirements = lifecycle["retirements"]
    ticketless_attempts = lifecycle["ticketlessAttempts"]
    ticketless_failures = lifecycle["ticketlessFailures"]
    ticketless_submissions = lifecycle["ticketlessSubmissions"]
    ticketless_publications = lifecycle["ticketlessPublications"]
    ticketless_retirements = lifecycle["ticketlessRetirements"]

    require(process_attempts == process_failures + process_publications + process_retirements,
            f"async JIT task attempts do not reconcile with terminal outcomes in {path}")
    require(process_attempts == ticket_attempts + ticketless_attempts,
            f"async JIT task attempts do not reconcile with tickets and ticketless attempts in {path}")
    require(process_failures == ticket_failures + ticketless_failures,
            f"async JIT failures do not reconcile with tickets and ticketless failures in {path}")
    require(process_submissions == ticket_submission_failures + ticketless_submissions,
            f"async JIT submission failures do not reconcile with tickets in {path}")
    require(process_publications == ticket_publications + ticketless_publications,
            f"async JIT publications do not reconcile with tickets in {path}")
    require(process_retirements == ticket_retirements + ticketless_retirements,
            f"async JIT retirements do not reconcile with tickets in {path}")
    return {
        "status": "passed",
        "processAttempts": process_attempts,
        "ticketAttempts": ticket_attempts,
        "ticketlessAttempts": ticketless_attempts,
        "processFailures": process_failures,
        "ticketFailures": ticket_failures,
        "ticketlessFailures": ticketless_failures,
        "processSubmissionFailures": process_submissions,
        "ticketSubmissionFailures": ticket_submission_failures,
        "ticketlessSubmissionFailures": ticketless_submissions,
        "processPublications": process_publications,
        "ticketPublications": ticket_publications,
        "ticketlessPublications": ticketless_publications,
        "processRetirements": process_retirements,
        "ticketRetirements": ticket_retirements,
        "ticketlessRetirements": ticketless_retirements,
    }


def observation_records(root: Path) -> list[tuple[str, JSON]]:
    """Read tier observations from an expanded cohort or its verified archive."""
    if root.is_file():
        records = []
        with tarfile.open(root, "r:gz") as archive:
            for member in archive:
                if not member.isfile() or not member.name.endswith("/tier-observations.json"):
                    continue
                payload = archive.extractfile(member)
                require(payload is not None, f"cannot read {member.name}")
                records.append((member.name, json.load(io.TextIOWrapper(payload, encoding="utf-8"))))
        return sorted(records)
    return [(str(path), json.loads(path.read_text(encoding="utf-8")))
            for path in sorted(
                path for lane in sorted(REQUIRED_LANES)
                for path in (root / lane).glob("**/tier-observations.json"))]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence", type=Path, help="service evidence directory")
    parser.add_argument("--fallback-evidence", type=Path,
                        help="cleanup-tiered evidence directory with promotion/fallback results")
    args = parser.parse_args()
    root = args.evidence.resolve()
    # Traverse lanes explicitly so the evidence scope is deterministic.
    observations = observation_records(root)
    require(observations, "no tier observations found")
    observed_lanes: set[str] = set()
    tier_totals = {
        tier: {
            "attempts": 0,
            "opcodeAttempts": 0,
            "instructions": 0,
            "completedInstructions": 0,
            **({"exits": 0} if tier == "trace" else {}),
        }
        for tier in REQUIRED_TIERS
    }
    tier_totals_by_lane = {
        lane: {
            tier: {
                "attempts": 0,
                "opcodeAttempts": 0,
                "instructions": 0,
                "completedInstructions": 0,
                **({"exits": 0} if tier == "trace" else {}),
            }
            for tier in REQUIRED_TIERS
        }
        for lane in sorted(REQUIRED_LANES)
    }
    borrowed_tier_totals_by_lane = {
        lane: {
            tier: {"attempts": 0, "opcodeAttempts": 0, "instructions": 0, "completedInstructions": 0}
            for tier in ("baseline", "jit", "optimized")
        }
        for lane in sorted(REQUIRED_LANES)
    }
    borrowed_profiles = 0
    typed_slot_units: set[str | None] = set()
    identities: set[tuple[str, int]] = set()
    observation_by_path = {Path(path).resolve(): record for path, record in observations} if root.is_dir() else {}
    fallback_and_deopt_by_lane = {
        lane: {"fallbacks": 0, "directFallbacks": 0, "indirectFallbacks": 0,
               "deoptimization": 0, "deoptimizationKnown": True,
               "checkedNativeCallFallbacks": 0, "checkedNativeCallFallbacksKnown": True,
               "checkedNativeCallFallbackReasons": {},
               "checkedNativeCallFallbackReasonsKnown": True}
        for lane in sorted(REQUIRED_LANES)
    }
    trace_exit_reasons_by_lane: dict[str, dict[str, int]] = {lane: {} for lane in sorted(REQUIRED_LANES)}
    request_events_by_lane = {lane: {"profiles": 0, "reconciledProfiles": 0,
                                    "missingProfiles": 0, "unresolvedProfiles": 0, "deoptimizations": 0,
                                    "nativeHandoffs": 0, "traceAttempts": 0,
                                    "traceExits": 0, "directFallbacks": 0,
                                    "indirectFallbacks": 0, "checkedNativeCallFallbacks": 0,
                                    "checkedNativeCallFallbacksKnown": True,
                                    "checkedNativeCallFallbackReasons": {},
                                    "checkedNativeCallFallbackReasonsKnown": True,
                                    "promotionEventsByType": {}, "promotionEventsKnown": True,
                                    "traceAsyncResumeOwnerRows": 0,
                                    "traceAsyncResumeOwnerObservations": 0,
                                    "traceAsyncResumeObservations": 0,
                                    "traceAsyncResumeOwnerAttributionKnown": True}
                             for lane in sorted(REQUIRED_LANES)}
    async_jit_profiles_by_lane = {lane: 0 for lane in sorted(REQUIRED_LANES)}
    async_jit_reconciliation_by_lane = {lane: {"profiles": 0, "processAttempts": 0,
                                               "ticketAttempts": 0, "ticketlessAttempts": 0,
                                               "processFailures": 0, "ticketFailures": 0,
                                               "ticketlessFailures": 0,
                                               "processSubmissionFailures": 0,
                                               "ticketSubmissionFailures": 0,
                                               "ticketlessSubmissionFailures": 0,
                                               "processPublications": 0,
                                               "ticketPublications": 0,
                                               "ticketlessPublications": 0,
                                               "processRetirements": 0,
                                               "ticketRetirements": 0,
                                               "ticketlessRetirements": 0,
                                               "status": "unknown"}
                                       for lane in sorted(REQUIRED_LANES)}
    async_jit_reconciliation_by_profile: list[JSON] = []
    for path, record in observations:
        lane = record.get("lane")
        require(lane in REQUIRED_LANES, f"unexpected lane in {path}")
        validate_candidate_generation_memory(record, path)
        observed_lanes.add(lane)
        if profile_schema_at_least(record.get("profileSchema"), 31):
            async_jit_profiles_by_lane[lane] += 1
        request_events = record.get("requestTierEventAttribution")
        lane_request_events = request_events_by_lane[lane]
        if profile_schema_at_least(record.get("profileSchema"), 37):
            require(isinstance(request_events, dict) and
                    request_events.get("functionPromotionEventsReconciliation") == "passed",
                    f"function promotion events do not reconcile in {path}")
        if profile_schema_at_least(record.get("profileSchema"), 38):
            require(isinstance(request_events, dict) and
                    request_events.get("traceAsyncResumeObservationsReconciliation") == "passed",
                    f"async-resume observations do not reconcile in {path}")
        if profile_schema_at_least(record.get("profileSchema"), 39):
            owner_rows, process_observations = validate_async_resume_owner_attribution(
                request_events, path)
            lane_request_events["traceAsyncResumeOwnerRows"] += len(owner_rows)
            lane_request_events["traceAsyncResumeOwnerObservations"] += process_observations
            lane_request_events["traceAsyncResumeObservations"] += process_observations
        if request_events is None:
            lane_request_events["missingProfiles"] += 1
            lane_request_events["checkedNativeCallFallbacksKnown"] = False
            lane_request_events["promotionEventsKnown"] = False
        else:
            require(isinstance(request_events, dict) and
                    request_events.get("schema") == "vj.request-tier-events/v1" and
                    request_events.get("incomplete") is False and
                    request_events.get("processReconciliation") == "passed" and
                    isinstance(request_events.get("entries"), list),
                    f"request tier events are incomplete or unreconciled in {path}")
            lane_request_events["profiles"] += 1
            lane_request_events["reconciledProfiles"] += 1
            unresolved = request_events.get("unresolvedEvents")
            require(isinstance(unresolved, list) and all(isinstance(value, str) for value in unresolved),
                    f"invalid unresolved request tier events in {path}")
            if unresolved:
                lane_request_events["unresolvedProfiles"] += 1
            if profile_schema_at_least(record.get("profileSchema"), 30):
                promotion_events = request_events.get("processPromotionEvents")
                require(isinstance(promotion_events, dict) and set(promotion_events) == {
                            "nativePromotion", "jitFeedbackThreshold", "optimizedFeedbackThreshold",
                            "traceFeedbackThreshold", "traceBackedgeThreshold", "traceAsyncResumeThreshold"} and
                        all(type(value) is int and value >= 0 for value in promotion_events.values()) and
                        request_events.get("promotionEventsReconciliation") == "passed",
                        f"invalid request promotion event totals in {path}")
                for event, value in promotion_events.items():
                    lane_request_events["promotionEventsByType"][event] = \
                        lane_request_events["promotionEventsByType"].get(event, 0) + value
            else:
                lane_request_events["promotionEventsKnown"] = False
            for field in ("deoptimizations", "nativeHandoffs", "traceAttempts", "traceExits",
                          "directFallbacks", "indirectFallbacks"):
                values = [entry.get(field) for entry in request_events["entries"]]
                require(all(type(value) is int and value >= 0 for value in values),
                        f"invalid request tier event {field} in {path}")
                lane_request_events[field] += sum(values)
            checked_values = [entry.get("checkedNativeCallFallbacks") for entry in request_events["entries"]]
            if profile_schema_at_least(record.get("profileSchema"), 28):
                require(all(type(value) is int and value >= 0 for value in checked_values),
                        f"invalid checked native call fallback request events in {path}")
                lane_request_events["checkedNativeCallFallbacks"] += sum(checked_values)
                if profile_schema_at_least(record.get("profileSchema"), 29):
                    for entry in request_events["entries"]:
                        reasons = entry.get("checkedNativeCallFallbackReasons")
                        require(isinstance(reasons, dict) and
                                all(isinstance(key, str) and key.isdecimal() and 0 <= int(key) < 6 and
                                    type(value) is int and value >= 0 for key, value in reasons.items()) and
                                sum(reasons.values()) == entry["checkedNativeCallFallbacks"],
                                f"invalid request checked native call fallback reasons in {path}")
                        for key, value in reasons.items():
                            lane_request_events["checkedNativeCallFallbackReasons"][key] = \
                                lane_request_events["checkedNativeCallFallbackReasons"].get(key, 0) + value
            else:
                lane_request_events["checkedNativeCallFallbacksKnown"] = False
                lane_request_events["checkedNativeCallFallbackReasonsKnown"] = False
        process_id = record.get("processId")
        entry_function = record.get("entryFunction")
        require(type(process_id) is int and process_id > 0, f"invalid process identity in {path}")
        require(type(entry_function) is int, f"invalid entry identity in {path}")
        require((lane, process_id) not in identities,
                f"duplicate process identity in {lane} lane: {process_id}")
        identities.add((lane, process_id))
        tiers = record.get("tiers")
        require(isinstance(tiers, dict), f"missing tier map in {path}")
        accounting = tiers.get("accounting")
        require(isinstance(accounting, dict), f"missing tier accounting in {path}")
        reconcile_request_trace_attribution(record, path)
        if profile_schema_at_least(record.get("profileSchema"), 32):
            native_tiers = ("baseline", "jit", "optimized", "trace")
            attempts_by_tier = accounting.get("nativeOpcodeAttemptsByTier")
            completions_by_tier = accounting.get("nativeOpcodeCompletionsByTier")
            attempts_total = accounting.get("nativeOpcodeAttempts")
            completions_total = accounting.get("nativeOpcodeCompletions")
            require(isinstance(attempts_by_tier, dict) and set(attempts_by_tier) == set(native_tiers) and
                    type(attempts_total) is int and attempts_total >= 0 and
                    all(type(attempts_by_tier[tier]) is int and attempts_by_tier[tier] >= 0
                        for tier in native_tiers),
                    f"missing or malformed v32 opcode-attempt accounting in {path}")
            require(sum(attempts_by_tier.values()) == attempts_total,
                    f"v32 opcode attempts do not reconcile in {path}")
            require(isinstance(completions_by_tier, dict) and set(completions_by_tier) == set(native_tiers) and
                    type(completions_total) is int and completions_total >= 0 and
                    all(type(completions_by_tier[tier]) is int and completions_by_tier[tier] >= 0
                        for tier in native_tiers),
                    f"missing or malformed v32 opcode-completion accounting in {path}")
            require(sum(completions_by_tier.values()) == completions_total,
                    f"v32 opcode completions do not reconcile in {path}")
            for tier in native_tiers:
                observation = tiers.get(tier)
                require(isinstance(observation, dict) and
                        observation.get("opcodeAttempts") == attempts_by_tier[tier] and
                        observation.get("completedInstructions") == completions_by_tier[tier],
                        f"v32 {tier} tier totals differ from process accounting in {path}")
        for tier in REQUIRED_TIERS:
            value = tiers.get(tier)
            require(isinstance(value, dict), f"missing {tier} tier in {path}")
            if tier == "typedSlot":
                typed_slot_units.add(validate_typed_slot_counters(
                    value, path, record.get("profileSchema")))
            attempts = value.get("attempts")
            instructions = value.get("instructions")
            opcode_attempts = value.get("opcodeAttempts")
            completed = value.get("completedInstructions")
            require(type(attempts) is int and attempts >= 0, f"invalid {tier} attempts in {path}")
            require(type(instructions) is int and instructions >= 0, f"invalid {tier} instructions in {path}")
            require(opcode_attempts is None or (type(opcode_attempts) is int and opcode_attempts >= 0),
                    f"invalid {tier} opcode attempts in {path}")
            require(completed is None or (type(completed) is int and completed >= 0),
                    f"invalid {tier} completed instructions in {path}")
            require(completed is None or opcode_attempts is None or completed <= opcode_attempts,
                    f"{tier} completed instructions exceed opcode attempts in {path}")
            require(instructions == 0 or attempts > 0,
                    f"{tier} instructions require a tier attempt in {path}")
            entry_completions = completed
            rooted_completed = value.get("rootedCompletedInstructions")
            borrowed_completed = value.get("borrowedCompletedInstructions")
            if (tier in ("baseline", "jit", "optimized") and value.get("attemptUnit") == "rooted-native-entry"
                    and (rooted_completed is not None or borrowed_completed is not None)):
                require(type(rooted_completed) is int and rooted_completed >= 0 and
                        type(borrowed_completed) is int and borrowed_completed >= 0 and
                        rooted_completed + borrowed_completed == completed,
                        f"{tier} rooted and borrowed completions do not reconcile in {path}")
                entry_completions = rooted_completed
            require(entry_completions is None or entry_completions == 0 or attempts > 0,
                    f"{tier} completed instructions require a tier attempt in {path}")
            if tier == "trace":
                exits = value.get("exits")
                require(type(exits) is int and exits >= 0,
                        f"invalid trace exits in {path}")
                require(exits == 0 or attempts > 0,
                        f"trace exits require a trace attempt in {path}")
                require(exits <= attempts,
                        f"trace exits exceed trace attempts in {path}")
                if profile_schema_at_least(record.get("profileSchema"), 25):
                    require(exits == attempts,
                            f"trace attempts do not reconcile with exits in {path}")
                reasons = accounting.get("traceExitReasons") if isinstance(accounting, dict) else None
                if reasons is not None:
                    require(isinstance(reasons, dict), f"invalid trace exit reasons in {path}")
                    reason_total = 0
                    for reason, count in reasons.items():
                        require(isinstance(reason, str) and reason.isascii() and reason.isdecimal() and
                                type(count) is int and count >= 0,
                                f"invalid trace exit reason counter in {path}")
                        reason_total += count
                        aggregate_reason = trace_exit_reasons_by_lane[lane]
                        aggregate_reason[reason] = aggregate_reason.get(reason, 0) + count
                    if profile_schema_at_least(record.get("profileSchema"), 25):
                        require(reason_total == exits,
                                f"trace exit reasons do not reconcile with exits in {path}")
            tier_totals[tier]["attempts"] += attempts
            tier_totals[tier]["instructions"] += instructions
            tier_totals_by_lane[lane][tier]["attempts"] += attempts
            tier_totals_by_lane[lane][tier]["instructions"] += instructions
            for aggregate in (tier_totals[tier], tier_totals_by_lane[lane][tier]):
                previous_attempts = aggregate["opcodeAttempts"]
                aggregate["opcodeAttempts"] = (
                    previous_attempts + opcode_attempts
                    if previous_attempts is not None and opcode_attempts is not None else None)
            if tier == "trace" or opcode_attempts is not None:
                for aggregate in (tier_totals[tier], tier_totals_by_lane[lane][tier]):
                    previous = aggregate["completedInstructions"]
                    aggregate["completedInstructions"] = (
                        previous + completed if previous is not None and completed is not None else None)
            elif tier != "trace":
                tier_totals[tier]["completedInstructions"] = None
                tier_totals_by_lane[lane][tier]["completedInstructions"] = None
            if tier == "trace":
                tier_totals[tier]["exits"] += exits
                tier_totals_by_lane[lane][tier]["exits"] += exits
        orphan_exits = record.get("execution", {}).get("nativeTraceOrphanExits", 0) \
            if isinstance(record.get("execution"), dict) else 0
        orphan_completions = record.get("execution", {}).get("nativeTraceOrphanCompletions", 0) \
            if isinstance(record.get("execution"), dict) else 0
        require(type(orphan_exits) is int and orphan_exits == 0,
                f"trace orphan exits present in {path}")
        require(type(orphan_completions) is int and orphan_completions == 0,
                f"trace orphan completions present in {path}")
        accounting_counts = {}
        for field in ("directCalls", "directCompletions", "directFallbacks",
                      "indirectFallbacks", "fallbacks", "nativeHandoffs"):
            value = accounting.get(field)
            require(type(value) is int and value >= 0,
                    f"invalid accounting field {field} in {path}")
            accounting_counts[field] = value
        require(accounting_counts["directCompletions"] + accounting_counts["directFallbacks"] <=
                accounting_counts["directCalls"],
                f"direct terminal outcomes exceed calls in {path}")
        require(accounting_counts["fallbacks"] ==
                accounting_counts["directFallbacks"] + accounting_counts["indirectFallbacks"],
                f"fallback aggregate disagrees with direct/indirect counts in {path}")
        lane_accounting = fallback_and_deopt_by_lane[lane]
        for field in ("fallbacks", "directFallbacks", "indirectFallbacks"):
            lane_accounting[field] += accounting_counts[field]
        checked_fallbacks = accounting.get("checkedNativeCallFallbacks")
        require(checked_fallbacks is None or (type(checked_fallbacks) is int and checked_fallbacks >= 0),
                f"invalid checked native call fallback accounting in {path}")
        if profile_schema_at_least(record.get("profileSchema"), 28):
            require(type(checked_fallbacks) is int,
                    f"missing checked native call fallback accounting in {path}")
        if checked_fallbacks is None:
            lane_accounting["checkedNativeCallFallbacksKnown"] = False
        else:
            lane_accounting["checkedNativeCallFallbacks"] += checked_fallbacks
        if profile_schema_at_least(record.get("profileSchema"), 29):
            reasons = accounting.get("checkedNativeCallFallbackReasons")
            require(isinstance(reasons, dict) and
                    all(isinstance(key, str) and key.isdecimal() and 0 <= int(key) < 6 and
                        type(value) is int and value >= 0 for key, value in reasons.items()) and
                    sum(reasons.values()) == checked_fallbacks,
                    f"invalid checked native call fallback reasons in {path}")
            lane_accounting.setdefault("checkedNativeCallFallbackReasons", {})
            for key, value in reasons.items():
                lane_accounting["checkedNativeCallFallbackReasons"][key] = \
                    lane_accounting["checkedNativeCallFallbackReasons"].get(key, 0) + value
        else:
            lane_accounting["checkedNativeCallFallbackReasonsKnown"] = False
        deoptimization = accounting.get("deoptimization")
        require(deoptimization == "unknown" or
                (type(deoptimization) is int and deoptimization >= 0),
                f"invalid deoptimization accounting in {path}")
        if type(deoptimization) is int:
            lane_accounting["deoptimization"] += deoptimization
        else:
            lane_accounting["deoptimizationKnown"] = False
        borrowed = tiers.get("borrowed")
        require(isinstance(borrowed, dict) and borrowed.get("overlapsRootedBudget") is True,
                f"borrowed overlap declaration missing in {path}")
        borrowed_catalogs = borrowed.get("catalogs")
        require(isinstance(borrowed_catalogs, dict), f"borrowed catalog totals missing in {path}")
        for tier in ("baseline", "jit", "optimized"):
            value = borrowed_catalogs.get(tier)
            require(isinstance(value, dict), f"missing borrowed {tier} tier in {path}")
            for field in ("attempts", "instructions"):
                count = value.get(field)
                require(type(count) is int and count >= 0,
                        f"invalid borrowed {tier} {field} in {path}")
            completed = value.get("completedInstructions")
            require(completed is None or (type(completed) is int and completed >= 0),
                    f"invalid borrowed {tier} completions in {path}")
            opcode_attempts = value.get("opcodeAttempts")
            require(opcode_attempts is None or (type(opcode_attempts) is int and opcode_attempts >= 0),
                    f"invalid borrowed {tier} opcode attempts in {path}")
            require(completed is None or opcode_attempts is None or completed <= opcode_attempts,
                    f"borrowed {tier} completions exceed opcode attempts in {path}")
            declared_borrowed = tiers[tier].get("borrowedCompletedInstructions")
            if tiers[tier].get("attemptUnit") == "rooted-native-entry" and declared_borrowed is not None:
                require(completed == declared_borrowed and (completed == 0 or value["attempts"] > 0),
                        f"borrowed {tier} completions do not reconcile with acquired entries in {path}")
            require(value["instructions"] == 0 or value["attempts"] > 0,
                    f"borrowed {tier} instructions require an acquired entry in {path}")
            borrowed_tier_totals_by_lane[lane][tier]["attempts"] += value["attempts"]
            previous_attempts = borrowed_tier_totals_by_lane[lane][tier]["opcodeAttempts"]
            borrowed_tier_totals_by_lane[lane][tier]["opcodeAttempts"] = (
                previous_attempts + opcode_attempts
                if previous_attempts is not None and opcode_attempts is not None else None)
            borrowed_tier_totals_by_lane[lane][tier]["instructions"] += value["instructions"]
            previous = borrowed_tier_totals_by_lane[lane][tier]["completedInstructions"]
            borrowed_tier_totals_by_lane[lane][tier]["completedInstructions"] = (
                previous + completed if previous is not None and completed is not None else None)
        borrowed_profiles += 1
    for lane in REQUIRED_LANES:
        lane_accounting = fallback_and_deopt_by_lane[lane]
        if not lane_accounting["checkedNativeCallFallbacksKnown"]:
            lane_accounting["checkedNativeCallFallbacks"] = None
        if not lane_accounting["checkedNativeCallFallbackReasonsKnown"]:
            lane_accounting["checkedNativeCallFallbackReasons"] = None
        lane_requests = request_events_by_lane[lane]
        if not lane_requests["checkedNativeCallFallbacksKnown"]:
            lane_requests["checkedNativeCallFallbacks"] = None
        if not lane_requests["checkedNativeCallFallbackReasonsKnown"]:
            lane_requests["checkedNativeCallFallbackReasons"] = None
    require(observed_lanes == REQUIRED_LANES, f"lane coverage is {sorted(observed_lanes)}")
    typed_slot_instruction_unit = comparable_typed_slot_unit(typed_slot_units)
    if typed_slot_instruction_unit is None:
        tier_totals["typedSlot"]["instructions"] = None
        for lane in REQUIRED_LANES:
            tier_totals_by_lane[lane]["typedSlot"]["instructions"] = None
    require_source_program_optimized(tier_totals_by_lane, borrowed_tier_totals_by_lane)
    require(all(values["attempts"] > 0 or values["instructions"] > 0 for values in tier_totals.values()),
            "not every coordinated tier executed at least one instruction")
    typed_slot_native_opcode_ratios = typed_slot_native_opcode_attempts_by_lane(
        tier_totals_by_lane, typed_slot_instruction_unit)
    fallback_lanes: list[str] = []
    if args.fallback_evidence:
        fallback_root = args.fallback_evidence.resolve()
        if fallback_root.is_file():
            fallback_records = []
            with tarfile.open(fallback_root, "r:gz") as archive:
                for member in archive:
                    if member.isfile() and member.name.endswith("/result.json"):
                        payload = archive.extractfile(member)
                        require(payload is not None, f"cannot read {member.name}")
                        fallback_records.append((member.name, json.load(io.TextIOWrapper(payload, encoding="utf-8"))))
        else:
            fallback_records = [(str(path), json.loads(path.read_text(encoding="utf-8")))
                                for path in sorted(fallback_root.glob("*/result.json"))]
        for path, record in fallback_records:
            require(record.get("promotionProbe") is True, f"promotion probe missing in {path}")
            fallback = record.get("tierFallback")
            require(isinstance(fallback, dict) and type(fallback.get("jitFailed")) is int
                    and fallback["jitFailed"] > 0
                    and fallback.get("cleanupContinuedAfterJitFailure") is True,
                    f"JIT failure did not prove fallback continuity in {path}")
            fallback_lanes.append(record.get("lane", Path(path).parent.name))
        require(set(fallback_lanes) == REQUIRED_LANES,
                f"fallback lane coverage is {sorted(set(fallback_lanes))}")
    promotion_events_by_lane = {lane: {
        "traceFiles": 0,
        "promotionEnabledEvents": 0,
        "nativePromotionEvents": 0,
        "jitFeedbackThresholdEvents": 0,
        "optimizedFeedbackThresholdEvents": 0,
        "jitCompileDurationEvents": 0,
        "jitPublishedEvents": 0,
        "jitFailedEvents": 0,
        "jitTaskAttempts": 0,
        "jitTicketlessAttempts": 0,
        "jitTicketlessFailedEvents": 0,
        "jitSubmitFailedEvents": 0,
        "jitTicketlessSubmitFailedEvents": 0,
        "jitTaskRetiredEvents": 0,
        "jitTicketlessRetiredEvents": 0,
        "jitTicketlessPublishedEvents": 0,
        "nativeOptimizedPublishedEvents": 0,
        "tracePromotionThresholdEvents": 0,
        "tracePromotionThresholdValues": set(),
        "traceBackedgeThresholdEvents": 0,
        "traceBackedgeThresholdValues": set(),
        "traceAsyncResumeThresholdEvents": 0,
        "traceAsyncResumeThresholdValues": set(),
        "tracePublishedEvents": 0,
        "jitCompileFailedDurationEvents": 0,
        "observedDurationsMs": {
            "jitCompile": 0.0, "jitCompileFailed": 0.0, "traceCompile": 0.0,
        },
        "durationAccounting": {
            "jitCompile": {"events": 0, "durationRecords": 0, "measuredSamples": 0,
                           "unmeasuredRepeatedEvents": 0, "minimumMs": None,
                           "maximumMs": None, "complete": True},
            "jitCompileFailed": {"events": 0, "durationRecords": 0, "measuredSamples": 0,
                                 "unmeasuredRepeatedEvents": 0, "minimumMs": None,
                                 "maximumMs": None, "complete": True},
            "traceCompile": {"events": 0, "durationRecords": 0, "measuredSamples": 0,
                             "unmeasuredRepeatedEvents": 0, "minimumMs": None,
                             "maximumMs": None, "complete": True},
        },
    } for lane in sorted(REQUIRED_LANES)}
    if root.is_dir():
        phases = {
            "cpp.component-tier.promotion-enabled": "promotionEnabledEvents",
            "cpp.component-tier.native-promotion.function.total": "nativePromotionEvents",
            "cpp.component-tier.jit-feedback-threshold.function.total": "jitFeedbackThresholdEvents",
            "cpp.component-tier.optimized-feedback-threshold.function.total": "optimizedFeedbackThresholdEvents",
            "cpp.component-tier.jit-compile-duration": "jitCompileDurationEvents",
            "cpp.component-tier.jit-published.function.total": "jitPublishedEvents",
            "cpp.component-tier.jit-failed.function.total": "jitFailedEvents",
            "cpp.component-tier.jit-task-attempt": "jitTaskAttempts",
            "cpp.component-tier.jit-ticketless-attempt": "jitTicketlessAttempts",
            "cpp.component-tier.jit-ticketless-failed": "jitTicketlessFailedEvents",
            "cpp.component-tier.jit-submit-failed": "jitSubmitFailedEvents",
            "cpp.component-tier.jit-ticketless-submit-failed": "jitTicketlessSubmitFailedEvents",
            "cpp.component-tier.jit-task-retired": "jitTaskRetiredEvents",
            "cpp.component-tier.jit-ticketless-retired": "jitTicketlessRetiredEvents",
            "cpp.component-tier.jit-ticketless-published": "jitTicketlessPublishedEvents",
            "cpp.component-tier.native-optimized-published": "nativeOptimizedPublishedEvents",
            "cpp.component-tier.trace-feedback-threshold.function.total": "tracePromotionThresholdEvents",
            "cpp.component-tier.trace-backedge-threshold.function.total": "traceBackedgeThresholdEvents",
            "cpp.component-tier.trace-async-resume-threshold.function.total": "traceAsyncResumeThresholdEvents",
            "cpp.component-tier.trace-published": "tracePublishedEvents",
            "cpp.component-tier.jit-compile-failed-duration": "jitCompileFailedDurationEvents",
        }
        threshold_values = {
            "cpp.component-tier.trace-feedback-threshold": "tracePromotionThresholdValues",
            "cpp.component-tier.trace-backedge-threshold": "traceBackedgeThresholdValues",
            "cpp.component-tier.trace-async-resume-threshold": "traceAsyncResumeThresholdValues",
        }
        for lane in sorted(REQUIRED_LANES):
            for trace_path in sorted((root / lane).glob("**/trace.jsonl")):
                events = promotion_events_by_lane[lane]
                observation = observation_by_path.get((trace_path.parent / "tier-observations.json").resolve())
                require(observation is not None and observation.get("lane") == lane,
                        f"lifecycle trace has no matching lane profile: {trace_path}")
                process_id = observation.get("processId")
                events["traceFiles"] += 1
                saw_event = False
                observed_promotion_events = {
                    "nativePromotion": 0,
                    "jitFeedbackThreshold": 0,
                    "optimizedFeedbackThreshold": 0,
                    "traceFeedbackThreshold": 0,
                    "traceBackedgeThreshold": 0,
                    "traceAsyncResumeThreshold": 0,
                }
                observed_jit_published_events = 0
                observed_jit_failed_events = 0
                observed_jit_compile_samples = 0
                observed_jit_compile_failed_samples = 0
                saw_jit_duration_summary = False
                jit_lifecycle = {"attempts": 0, "ticketlessAttempts": 0,
                                 "ticketlessFailures": 0, "submissions": 0,
                                 "ticketlessSubmissions": 0, "ticketlessPublications": 0,
                                 "retirements": 0, "ticketlessRetirements": 0}
                jit_lifecycle_phases = {
                    "cpp.component-tier.jit-task-attempt": "attempts",
                    "cpp.component-tier.jit-ticketless-attempt": "ticketlessAttempts",
                    "cpp.component-tier.jit-ticketless-failed": "ticketlessFailures",
                    "cpp.component-tier.jit-submit-failed": "submissions",
                    "cpp.component-tier.jit-ticketless-submit-failed": "ticketlessSubmissions",
                    "cpp.component-tier.jit-ticketless-published": "ticketlessPublications",
                    "cpp.component-tier.jit-task-retired": "retirements",
                    "cpp.component-tier.jit-ticketless-retired": "ticketlessRetirements",
                }
                phase_to_promotion_event = {
                    "cpp.component-tier.native-promotion.function.total": "nativePromotion",
                    "cpp.component-tier.jit-feedback-threshold.function.total": "jitFeedbackThreshold",
                    "cpp.component-tier.optimized-feedback-threshold.function.total": "optimizedFeedbackThreshold",
                    "cpp.component-tier.trace-feedback-threshold.function.total": "traceFeedbackThreshold",
                    "cpp.component-tier.trace-backedge-threshold.function.total": "traceBackedgeThreshold",
                    "cpp.component-tier.trace-async-resume-threshold.function.total": "traceAsyncResumeThreshold",
                }
                for line in trace_path.read_text(encoding="utf-8").splitlines():
                    if not line.strip():
                        continue
                    event = json.loads(line)
                    require(type(event.get("trace_pid")) is int and event["trace_pid"] == process_id,
                            f"lifecycle trace and profile belong to different processes: {trace_path}")
                    saw_event = True
                    phase = event.get("phase")
                    if event.get("kind") == "duration-summary":
                        repeat_count = event.get("sample_count")
                    else:
                        repeat_count = event.get("count", 1) if event.get("kind") == "repeat" else 1
                    require(type(repeat_count) is int and repeat_count > 0,
                            f"invalid lifecycle event repeat count in {trace_path}")
                    field = phases.get(phase)
                    if field:
                        events[field] += repeat_count
                        if field == "jitPublishedEvents":
                            observed_jit_published_events += repeat_count
                        elif field == "jitFailedEvents":
                            observed_jit_failed_events += repeat_count
                        elif field == "jitCompileDurationEvents":
                            observed_jit_compile_samples += repeat_count
                        elif field == "jitCompileFailedDurationEvents":
                            observed_jit_compile_failed_samples += repeat_count
                            saw_jit_duration_summary = True
                        duration = event.get("duration_ms", 0)
                        require(type(duration) in (int, float) and duration >= 0,
                                f"invalid tier lifecycle duration in {trace_path}")
                        duration_kind = {
                            "cpp.component-tier.jit-compile-duration": "jitCompile",
                            "cpp.component-tier.jit-compile-failed-duration": "jitCompileFailed",
                            "cpp.component-tier.trace-published": "traceCompile",
                        }.get(phase)
                        if duration_kind:
                            accounting = events["durationAccounting"][duration_kind]
                            accounting["events"] += repeat_count
                            current_min = accounting["minimumMs"]
                            current_max = accounting["maximumMs"]
                            if event.get("kind") == "duration-summary":
                                if duration_kind in {"jitCompile", "jitCompileFailed"}:
                                    saw_jit_duration_summary = True
                                duration_sum = event.get("duration_sum_ms")
                                duration_min = event.get("duration_min_ms")
                                duration_max = event.get("duration_max_ms")
                                require(type(duration_sum) in (int, float) and duration_sum >= 0 and
                                        abs(duration - duration_sum) <= 1e-6 and
                                        type(duration_min) in (int, float) and duration_min >= 0 and
                                        type(duration_max) in (int, float) and duration_max >= duration_min,
                                        f"invalid lifecycle duration summary in {trace_path}")
                                accounting["durationRecords"] += 1
                                accounting["measuredSamples"] += repeat_count
                                accounting["minimumMs"] = duration_min if current_min is None else min(current_min, duration_min)
                                accounting["maximumMs"] = duration_max if current_max is None else max(current_max, duration_max)
                                events["observedDurationsMs"][duration_kind] += duration_sum
                            elif event.get("kind") == "repeat" and repeat_count > 1:
                                if duration == 0:
                                    accounting["unmeasuredRepeatedEvents"] += repeat_count
                                else:
                                    accounting["durationRecords"] += 1
                                    accounting["measuredSamples"] += 1
                                    accounting["unmeasuredRepeatedEvents"] += repeat_count - 1
                                    accounting["minimumMs"] = duration if current_min is None else min(current_min, duration)
                                    accounting["maximumMs"] = duration if current_max is None else max(current_max, duration)
                                    events["observedDurationsMs"][duration_kind] += duration
                            else:
                                accounting["durationRecords"] += 1
                                accounting["measuredSamples"] += 1
                                accounting["minimumMs"] = duration if current_min is None else min(current_min, duration)
                                accounting["maximumMs"] = duration if current_max is None else max(current_max, duration)
                                events["observedDurationsMs"][duration_kind] += duration
                            accounting["complete"] = (
                                accounting["measuredSamples"] == accounting["events"]
                            )
                    jit_lifecycle_field = jit_lifecycle_phases.get(phase)
                    if jit_lifecycle_field:
                        jit_lifecycle[jit_lifecycle_field] += repeat_count
                    promotion_event = phase_to_promotion_event.get(phase)
                    if promotion_event:
                        observed_promotion_events[promotion_event] += repeat_count
                    for threshold_phase, values_field in threshold_values.items():
                        prefix = threshold_phase + ".value."
                        if isinstance(phase, str) and phase.startswith(prefix):
                            value_text = phase[len(prefix):]
                            require(value_text.isdecimal() and int(value_text) > 0,
                                    f"invalid configured threshold value in {trace_path}")
                            events[values_field].add(int(value_text))
                require(saw_event, f"lifecycle trace is empty: {trace_path}")
                if profile_schema_at_least(observation.get("profileSchema"), 31):
                    jit_lifecycle.update({
                        "failures": observed_jit_failed_events,
                        "publications": observed_jit_published_events,
                    })
                    reconciliation = reconcile_async_jit_lifecycle(
                        observation, jit_lifecycle, str(trace_path))
                    require(reconciliation is not None,
                            f"async JIT lifecycle reconciliation unavailable in {trace_path}")
                    reconciliation.update({"lane": lane, "processId": process_id,
                                           "profile": str((trace_path.parent / "tier-observations.json").resolve())})
                    async_jit_reconciliation_by_profile.append(reconciliation)
                    lane_jit = async_jit_reconciliation_by_lane[lane]
                    lane_jit["profiles"] += 1
                    for key, value in reconciliation.items():
                        if key in lane_jit and key != "status":
                            lane_jit[key] += value
                    lane_jit["status"] = "passed"
                if saw_jit_duration_summary:
                    require(observed_jit_compile_samples == observed_jit_published_events,
                            f"JIT publication count differs from successful compile-duration samples in {trace_path}")
                    require(observed_jit_compile_failed_samples == observed_jit_failed_events,
                            f"JIT failure count differs from failed compile-duration samples in {trace_path}")
                request_event_attribution = observation.get("requestTierEventAttribution")
                expected_promotion_events = (request_event_attribution.get("processPromotionEvents")
                    if isinstance(request_event_attribution, dict) else None)
                if profile_schema_at_least(observation.get("profileSchema"), 30):
                    require(expected_promotion_events == observed_promotion_events,
                            f"request promotion triggers differ from process lifecycle events in {trace_path}")
                    events["requestPromotionEventProfilesReconciled"] = \
                        events.get("requestPromotionEventProfilesReconciled", 0) + 1
            events = promotion_events_by_lane[lane]
            events["tracePromotionThresholdValues"] = sorted(events["tracePromotionThresholdValues"])
            events["traceBackedgeThresholdValues"] = sorted(events["traceBackedgeThresholdValues"])
            events["traceAsyncResumeThresholdValues"] = sorted(events["traceAsyncResumeThresholdValues"])
            if (events.get("requestPromotionEventProfilesReconciled", 0) !=
                    request_events_by_lane[lane]["profiles"] or
                    events["traceFiles"] != request_events_by_lane[lane]["profiles"]):
                request_events_by_lane[lane]["promotionEventsKnown"] = False
    for events in promotion_events_by_lane.values():
        if events["traceFiles"] == 0:
            for field in events:
                if field != "traceFiles":
                    events[field] = None
            events["status"] = "unknown"
        else:
            events["status"] = "observed"
    for lane, reconciliation in async_jit_reconciliation_by_lane.items():
        expected_profiles = async_jit_profiles_by_lane[lane]
        if expected_profiles == 0:
            reconciliation["status"] = "not-applicable"
        elif reconciliation["profiles"] != expected_profiles:
            reconciliation["status"] = "incomplete"
        else:
            reconciliation["status"] = "passed"
    result = {
        "schema": "vj.coordinated-tier-coverage.v1",
        "scope": "current service evidence",
        "counterSemantics": {
            "attempts": "tier-entry attempts; typedSlot uses the checked advance-slice unit below",
            "opcodeAttempts": "native opcode entries attributed to the operation's execution region; trace excludes optimized continuation outside trace regions",
            "instructions": "typedSlot uses the reported typedSlotInstructionUnit; rooted consumed budget steps for baseline/JIT/optimized; completed trace opcodes for trace",
            "completedInstructions": "successful native opcode commits; trace counts completed trace-region suffixes, and optimized includes non-trace continuation outside trace regions",
            "typedSlotNativeOpcodeAttempts": "validated checked-dispatch steps divided by native opcode attempts in the same logical VJ opcode-attempt unit; reports baseline-only and all-native-tier ratios; excludes budget steps, completions, borrowed budget, CPU time, and machine-code instructions",
            "typedSlot": {
                "attempts": "checked advance calls that reach a slot-validated dispatch; at most one per call",
                "instructions": "profile-schema-specific checked counter; cross-profile aggregation requires one shared schema and unit",
                "opcodeInstructions": "checked dispatch steps grouped by opcode; counts sum to instructions",
                "opcodeAttempts": "not measured; null rather than inferred from dispatch steps",
                "completedInstructions": "not measured; null rather than inferred from dispatch steps",
            },
            "borrowed": "separately attributed overlapping budget and completion view; do not add borrowed budget to rooted totals",
            "fallbacks": "native direct and indirect helper handoffs; checked caller fallback is a separate event and is not included",
            "lifecycleEvents": "event counts include compressed repeats and duration-summary sample_count; duration summaries carry total, minimum, and maximum across measured samples; legacy repeats mark unmeasured events explicitly",
            "missingLifecycleTrace": "lifecycle counts and durations are unknown when a lane has no trace file; observed means at least one file was read, not complete process or request attribution",
            "asyncJitAttempts": "each admitted asynchronous JIT worker start; request-ticket attempts are attributed separately, and ticketless work has explicit lifecycle events",
            "asyncJitFailures": "worker compile failures, excluding submission failures; request-ticket failure categories are reconciled separately from ticketless failures",
            "checkedNativeCallFallbacks": "checked direct call attempted a native callee but published the managed-call boundary; distinct from native helper handoffs and deoptimization",
            "checkedNativeCallFallbackReasons": {
                "0": "eligibility rejected", "1": "required context unavailable",
                "2": "eligibility proof resource failure", "3": "target body unavailable",
                "4": "scheduler quantum too small", "5": "native machine entry unavailable",
            },
        },
        "evidence": str(root),
        "lanes": sorted(observed_lanes),
        "observationFiles": len(observations),
        "typedSlotInstructionUnit": typed_slot_instruction_unit,
        "typedSlotNativeOpcodeAttemptsByLane": typed_slot_native_opcode_ratios,
        "borrowedOverlapProfiles": borrowed_profiles,
        "fallbackLanes": sorted(fallback_lanes),
        "tierTotals": tier_totals,
        "tierTotalsByLane": tier_totals_by_lane,
        "borrowedTierTotalsByLane": borrowed_tier_totals_by_lane,
        "fallbackAndDeoptimizationByLane": fallback_and_deopt_by_lane,
        "traceExitReasonsByLane": trace_exit_reasons_by_lane,
        "requestEventAttributionByLane": request_events_by_lane,
        "requestEventAttributionComplete": all(
            value["profiles"] > 0 and value["missingProfiles"] == 0 and value["unresolvedProfiles"] == 0
            and value["promotionEventsKnown"]
            for value in request_events_by_lane.values()),
        "promotionAndTraceEventsByLane": promotion_events_by_lane,
        "asyncJitLifecycleReconciliationByLane": async_jit_reconciliation_by_lane,
        "asyncJitLifecycleReconciliationByProfile": async_jit_reconciliation_by_profile,
        "asyncJitLifecycleReconciliationComplete": (
            sum(async_jit_profiles_by_lane.values()) > 0 and
            all(async_jit_reconciliation_by_lane[lane]["profiles"] == expected
                for lane, expected in async_jit_profiles_by_lane.items()) and
            all(value["status"] in {"passed", "not-applicable"}
                for value in async_jit_reconciliation_by_lane.values())),
        "identities": [{"lane": lane, "processId": process_id} for lane, process_id in sorted(identities)],
        "result": "passed",
        "nodeComparisons": "not run",
        "performance": "unknown",
    }
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
