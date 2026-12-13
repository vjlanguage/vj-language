#!/usr/bin/env bash
# Write a stable dynamic-link dependency inventory for one formal release stage.

set -euo pipefail

if [ "$#" -ne 2 ]; then
    echo "usage: $0 <release-stage-root> <output-file>" >&2
    exit 2
fi

stage_root="$1"
output_file="$2"
test -d "$stage_root/bin"
test -d "$stage_root/lib"

collect_artifacts() {
    find "$stage_root/bin" -type f -print
    find "$stage_root/lib" -type f \( -name '*.dylib' -o -name '*.so' -o -name '*.so.*' \) -print
    if [ -d "$stage_root/libexec/vj-linker" ]; then
        find "$stage_root/libexec/vj-linker/bin" -type f -print
        find "$stage_root/libexec/vj-linker/lib" -type f \( -name '*.dylib' -o -name '*.so' -o -name '*.so.*' \) -print
    fi
}

{
    printf '# VJ release runtime dependency inventory\n'
    printf '# bundle root paths are normalized as <bundle>\n'
    while IFS= read -r artifact; do
        relative_artifact="${artifact#"$stage_root"/}"
        printf 'artifact %s\n' "$relative_artifact"
        if command -v otool >/dev/null; then
            otool -L "$artifact" | awk 'NR > 1 { print "dependency " $1 }'
        elif command -v ldd >/dev/null; then
            if ! readelf -W -d "$artifact" 2>/dev/null | grep -q '(NEEDED)'; then
                printf 'dependency none (no shared-library inputs)\n'
            else
                ldd "$artifact" \
                    | sed -E 's/ \(0x[[:xdigit:]]+\)//g' \
                    | sed "s#${stage_root}#<bundle>#g" \
                    | sed 's/^/dependency /'
            fi
        else
            echo "need otool or ldd to write release dependency inventory" >&2
            exit 1
        fi
    done < <(collect_artifacts | LC_ALL=C sort)
} > "$output_file"
