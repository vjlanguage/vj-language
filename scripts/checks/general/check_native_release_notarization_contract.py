#!/usr/bin/env python3
"""Keep production macOS notarization evidence inside the shipped bundle."""

from pathlib import Path
import sys


WORKFLOW = Path(".github/workflows/native-llvm-release-manual.yml")
PACKAGE_SCRIPT = Path("scripts/build/release/package_artifacts.sh")
REQUIRED = (
    'notarization_record="$bundle_parent/$bundle_name/NOTARIZATION.json"',
    'xcrun notarytool submit "$notarization_zip" --key "$key_path" --key-id "$NOTARY_KEY_ID" --issuer "$NOTARY_ISSUER" --wait --output-format json > "$notarization_record"',
    'grep -E \'"status"[[:space:]]*:[[:space:]]*"Accepted"\' "$notarization_record" >/dev/null',
    'find "$bundle_name" -type f -print | LC_ALL=C sort > "$bundle_name/MANIFEST"',
)


def main() -> int:
    text = WORKFLOW.read_text(encoding="utf-8")
    missing = [line for line in REQUIRED if line not in text]
    if missing:
        for line in missing:
            print(f"missing notarization workflow contract: {line}", file=sys.stderr)
        return 1
    if 'xcrun stapler staple' in text:
        print("raw VJ tar workflow must not claim unsupported stapling", file=sys.stderr)
        return 1
    package_text = PACKAGE_SCRIPT.read_text(encoding="utf-8")
    for line in (
        'notarization_record="$bundle_root/NOTARIZATION.json"',
        'production macOS stage is missing notarization evidence:',
        'production macOS stage notarization was not accepted:',
        'grep -F "NOTARIZATION.json" "$bundle_root/MANIFEST" >/dev/null',
    ):
        if line not in package_text:
            print(f"missing production package notarization contract: {line}", file=sys.stderr)
            return 1
    print("native release notarization contract passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
