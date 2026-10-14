#!/bin/bash
# check-links.sh — verify relative Markdown links in project documentation
#
# Usage:
#   ./scripts/lib/maintenance/check-links.sh                    # all docs/*.md, README.md, CLAUDE.md
#   ./scripts/lib/maintenance/check-links.sh --scope migration  # docs/migration/cpp20 + design + guides
#   ./scripts/lib/maintenance/check-links.sh --quiet docs/foo.md
#   ./scripts/lib/maintenance/check-links.sh path/to/file.md

set -euo pipefail

VJ_ROOT="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$VJ_ROOT"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

QUIET=false
SCOPE=""
FILES=()

while [[ $# -gt 0 ]]; do
    case "$1" in
        -q|--quiet) QUIET=true; shift ;;
        --scope)
            SCOPE="${2:-}"
            shift 2
            ;;
        -h|--help)
            cat <<'EOF'
Usage: ./scripts/lib/maintenance/check-links.sh [OPTIONS] [file.md ...]

Options:
  --scope NAME   Limit scan: migration (W17 docs), design, guides
  --quiet        Only print failures and summary
  -h, --help     Show this help

Exits 0 when all checked internal links resolve to existing paths.
EOF
            exit 0
            ;;
        *)
            FILES+=("$1")
            shift
            ;;
    esac
done

if [[ ${#FILES[@]} -eq 0 ]]; then
    case "$SCOPE" in
        migration)
            while IFS= read -r -d '' f; do FILES+=("$f"); done < <(
                find docs/migration/cpp20 docs/design/architecture-overview.md docs/design/PARSER.md \
                    docs/CONTRIBUTING.md docs/guides/TESTING.md -name '*.md' -print0 2>/dev/null
            )
            ;;
        design)
            while IFS= read -r -d '' f; do FILES+=("$f"); done < <(
                find docs/design -name '*.md' -print0 2>/dev/null
            )
            ;;
        guides)
            while IFS= read -r -d '' f; do FILES+=("$f"); done < <(
                find docs/guides -name '*.md' -print0 2>/dev/null
            )
            ;;
        "")
            while IFS= read -r -d '' f; do FILES+=("$f"); done < <(
                find docs README.md CLAUDE.md -name '*.md' -print0 2>/dev/null
            )
            ;;
        *)
            echo "Unknown scope: $SCOPE" >&2
            exit 2
            ;;
    esac
fi

checked=0
broken=0
skipped=0

log_info() {
    [[ "$QUIET" == true ]] || echo -e "${GREEN}[INFO]${NC} $*"
}

log_err() {
    echo -e "${RED}[ERROR]${NC} $*"
}

resolve_path() {
    local base_dir="$1"
    local target="$2"
    local base_abs
    base_abs="$(cd "$base_dir" && pwd)"
    python3 -c 'import os, sys
root, base, t = sys.argv[1:4]
if t.startswith("/"):
    print(os.path.normpath(os.path.join(root, t.lstrip("/"))))
else:
    print(os.path.normpath(os.path.join(base, t)))' "$VJ_ROOT" "$base_abs" "$target"
}

looks_like_doc_link() {
    local t="$1"
    # Skip bare identifiers from code samples: (const), (auto), (vm,)
    if [[ "$t" =~ ^[a-zA-Z_][a-zA-Z0-9_]*$ ]]; then
        return 1
    fi
    # Require path-like target: slash, extension, or parent traversal
    if [[ "$t" == *"/"* ]] || [[ "$t" == *"."* ]] || [[ "$t" == ..* ]]; then
        return 0
    fi
    return 1
}

check_link() {
    local source_file="$1"
    local link_target="$2"
    local source_dir
    source_dir="$(dirname "$source_file")"

    link_target="${link_target%% *}"
    link_target="${link_target%%#*}"

    [[ -z "$link_target" ]] && return 0
    [[ "$link_target" =~ ^(https?://|mailto:|ftp://) ]] && { ((skipped++)) || true; return 0; }

    if ! looks_like_doc_link "$link_target"; then
        ((skipped++)) || true
        return 0
    fi

    local resolved
    resolved="$(resolve_path "$source_dir" "$link_target")"

    ((checked++)) || true
    if [[ -e "$resolved" ]]; then
        return 0
    fi

    log_err "Broken link in ${source_file}: ${link_target}"
    log_err "  → resolved: ${resolved}"
    ((broken++)) || true
    return 1
}

log_info "Checking Markdown links (${#FILES[@]} file(s), scope=${SCOPE:-all})"

for md_file in "${FILES[@]}"; do
    [[ -f "$md_file" ]] || continue
    while IFS= read -r link; do
        [[ -z "$link" ]] && continue
        check_link "$md_file" "$link" || true
    done < <(
        grep -oE '\[[^]]+\]\([^)]+\)' "$md_file" \
            | grep -v '^\!\[' \
            | sed -E 's/^\[[^]]*\]\(([^)]*)\)$/\1/' \
            | sort -u
    )
done

echo ""
if [[ $broken -eq 0 ]]; then
    echo -e "${GREEN}Link check passed${NC}: ${checked} internal, ${skipped} skipped"
    exit 0
fi

echo -e "${RED}Link check failed${NC}: ${broken} broken, ${checked} checked, ${skipped} skipped"
exit 1
