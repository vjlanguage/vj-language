#!/usr/bin/env python3
"""Check the B08 soak runner's portable report-file ownership contract."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
SCRIPT = ROOT / "scripts/benchmarks/run_vj_network_soak.sh"


def validate(source: str) -> None:
    if 'report_path="$(mktemp "$output_dir/report.XXXXXX")"' not in source:
        raise AssertionError("soak runner must own reports in its evidence directory")
    if 'BENCHMARK_NATIVE_BUILD_PARENT="$output_dir/native-build"' not in source:
        raise AssertionError("soak runner must own native build artifacts")
    if '[[ ! -s "$report_path" ]]' not in source:
        raise AssertionError("soak runner must reject a missing/empty benchmark report")
    if 'mktemp /tmp/vj-network-soak.XXXXXX.json' in source:
        raise AssertionError("system-temp report ownership contract remains")


def main() -> int:
    source = SCRIPT.read_text(encoding="utf-8")
    validate(source)
    broken = source.replace(
        'report_path="$(mktemp "$output_dir/report.XXXXXX")"',
        'report_path="$(mktemp /tmp/vj-network-soak.XXXXXX.json)"',
    ).replace('    if [[ ! -s "$report_path" ]]; then\n', '    if false; then\n')
    try:
        validate(broken)
    except AssertionError:
        print("VJ B08 soak contract: portable positive and mutated-negative PASS")
        return 0
    raise AssertionError("mutated non-portable soak runner was accepted")


if __name__ == "__main__":
    raise SystemExit(main())
