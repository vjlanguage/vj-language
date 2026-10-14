#!/usr/bin/env bash

# Script to rename all markdown files in docs/ to lowercase with hyphens
# Usage: ./scripts/quality/rename-docs-lowercase.sh [--dry-run]

set -euo pipefail

DOCS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../" && pwd)/docs"
DRY_RUN=false

# Parse arguments
if [[ "${1:-}" == "--dry-run" ]]; then
    DRY_RUN=true
    echo "🔍 DRY RUN MODE - No files will be renamed"
    echo ""
fi

# Color output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

renamed_count=0
skipped_count=0
error_count=0

echo "📝 Renaming markdown files in: $DOCS_DIR"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo ""

# Function to convert filename to lowercase with hyphens
convert_filename() {
    local filename="$1"
    local basename="${filename%.md}"
    local extension="${filename##*.}"
    
    # Convert to lowercase and replace underscores/spaces with hyphens
    local new_basename=$(echo "$basename" | tr '[:upper:]' '[:lower:]' | tr '_' '-' | tr ' ' '-')
    
    # Remove multiple consecutive hyphens
    new_basename=$(echo "$new_basename" | sed 's/-\+/-/g')
    
    # Remove leading/trailing hyphens
    new_basename=$(echo "$new_basename" | sed 's/^-//;s/-$//')
    
    echo "${new_basename}.${extension}"
}

# Find all markdown files and process them
while IFS= read -r filepath; do
    # Get directory and filename
    dir=$(dirname "$filepath")
    filename=$(basename "$filepath")
    
    # Skip hidden files (starting with .)
    if [[ "$filename" == .* ]]; then
        continue
    fi
    
    # Skip files that should remain as-is (common conventions)
    if [[ "$filename" == "README.md" || "$filename" == "CONTRIBUTING.md" || "$filename" == "LICENSE.md" || "$filename" == "CHANGELOG.md" ]]; then
        echo -e "${BLUE}⊘${NC} Skip: $filename (convention filename)"
        ((skipped_count++))
        continue
    fi
    
    # Convert filename
    new_filename=$(convert_filename "$filename")
    
    # Skip if already correct
    if [[ "$filename" == "$new_filename" ]]; then
        echo -e "${BLUE}⊘${NC} Skip: $filename (already lowercase with hyphens)"
        ((skipped_count++))
        continue
    fi
    
    new_filepath="$dir/$new_filename"
    
    # Check if it's a case-only rename (same file on case-insensitive filesystems)
    is_case_only_rename=false
    if [[ -e "$new_filepath" ]]; then
        # Check if they're the same inode (same file)
        if [[ -e "$filepath" ]] && [[ "$(stat -f %i "$filepath" 2>/dev/null || stat -c %i "$filepath" 2>/dev/null)" == "$(stat -f %i "$new_filepath" 2>/dev/null || stat -c %i "$new_filepath" 2>/dev/null)" ]]; then
            is_case_only_rename=true
        fi
    fi
    
    # Check if target already exists (and it's not a case-only rename)
    if [[ -e "$new_filepath" && "$filepath" != "$new_filepath" && "$is_case_only_rename" == false ]]; then
        echo -e "${RED}✗${NC} Error: $filename → $new_filename (target already exists and is different file)"
        ((error_count++))
        continue
    fi
    
    # Rename the file
    if [[ "$DRY_RUN" == true ]]; then
        echo -e "${YELLOW}→${NC} Would rename: $filename → $new_filename"
        ((renamed_count++))
    else
        if mv "$filepath" "$new_filepath"; then
            echo -e "${GREEN}✓${NC} Renamed: $filename → $new_filename"
            ((renamed_count++))
        else
            echo -e "${RED}✗${NC} Failed: $filename → $new_filename"
            ((error_count++))
        fi
    fi
done < <(find "$DOCS_DIR" -type f -name "*.md" | sort)

echo ""
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "📊 Summary:"
echo "   Renamed:  $renamed_count files"
echo "   Skipped:  $skipped_count files"
echo "   Errors:   $error_count files"
echo ""

if [[ "$DRY_RUN" == true ]]; then
    echo -e "${YELLOW}ℹ${NC}  This was a dry run. Run without --dry-run to apply changes."
    echo ""
fi

if [[ $error_count -gt 0 ]]; then
    echo -e "${RED}⚠${NC}  Some files had errors. Please review and fix manually."
    exit 1
fi

if [[ "$DRY_RUN" == false && $renamed_count -gt 0 ]]; then
    echo -e "${GREEN}✓${NC} All files renamed successfully!"
    echo ""
    echo "📝 Next steps:"
    echo "   1. Update any links/references in documentation"
    echo "   2. Update .organization-index.md if needed"
    echo "   3. Commit the changes"
fi
