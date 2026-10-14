#!/bin/bash
# Documentation generation script for vjlanguage
# Uses Doxygen to generate API documentation

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
DOXYFILE="$PROJECT_ROOT/Doxyfile"
OUTPUT_DIR="$PROJECT_ROOT/docs/generated"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

print_info() {
    echo -e "${GREEN}[INFO]${NC} $1"
}

print_warn() {
    echo -e "${YELLOW}[WARN]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# Check if Doxygen is installed
check_doxygen() {
    if ! command -v doxygen &> /dev/null; then
        print_error "Doxygen is not installed."
        echo ""
        echo "Install Doxygen using:"
        echo "  macOS:   brew install doxygen graphviz"
        echo "  Ubuntu:  sudo apt-get install doxygen graphviz"
        echo "  Fedora:  sudo dnf install doxygen graphviz"
        echo "  Windows: choco install doxygen.install graphviz"
        exit 1
    fi
}

# Check if Graphviz (dot) is installed for diagrams
check_graphviz() {
    if ! command -v dot &> /dev/null; then
        print_warn "Graphviz (dot) is not installed. Diagrams will be disabled."
        print_warn "Install with: brew install graphviz (macOS) or apt-get install graphviz (Linux)"
        return 1
    fi
    return 0
}

# Show help
show_help() {
    echo "vjlanguage Documentation Generator"
    echo ""
    echo "Usage: $0 [OPTIONS]"
    echo ""
    echo "Options:"
    echo "  -h, --help     Show this help message"
    echo "  -c, --clean    Clean generated documentation"
    echo "  -o, --open     Open documentation in browser after generation"
    echo "  -q, --quiet    Suppress Doxygen output"
    echo "  --check        Check Doxygen installation only"
    echo ""
    echo "Examples:"
    echo "  $0              Generate documentation"
    echo "  $0 --open       Generate and open in browser"
    echo "  $0 --clean      Remove generated docs"
}

# Clean generated docs
clean_docs() {
    print_info "Cleaning generated documentation..."
    rm -rf "$OUTPUT_DIR"
    print_info "Done."
}

# Generate documentation
generate_docs() {
    local quiet=$1
    
    check_doxygen
    
    print_info "Generating documentation..."
    print_info "Using Doxyfile: $DOXYFILE"
    print_info "Output directory: $OUTPUT_DIR"
    
    # Create output directory if needed
    mkdir -p "$OUTPUT_DIR"
    
    # Check for Graphviz
    if ! check_graphviz; then
        print_info "Continuing without diagram generation..."
    fi
    
    # Run Doxygen
    cd "$PROJECT_ROOT"
    if [ "$quiet" = true ]; then
        doxygen "$DOXYFILE" > /dev/null 2>&1
    else
        doxygen "$DOXYFILE"
    fi
    
    print_info "Documentation generated successfully!"
    print_info "HTML: $OUTPUT_DIR/html/index.html"
    print_info "Man pages: $OUTPUT_DIR/man/"
    
    # Check for warnings
    if [ -f "$OUTPUT_DIR/doxygen_warnings.log" ]; then
        local warn_count=$(wc -l < "$OUTPUT_DIR/doxygen_warnings.log" | tr -d ' ')
        if [ "$warn_count" -gt 0 ]; then
            print_warn "Doxygen produced $warn_count warning(s). See: $OUTPUT_DIR/doxygen_warnings.log"
        fi
    fi
}

# Open docs in browser
open_docs() {
    local html_index="$OUTPUT_DIR/html/index.html"
    
    if [ ! -f "$html_index" ]; then
        print_error "Documentation not found. Run without --open first."
        exit 1
    fi
    
    print_info "Opening documentation in browser..."
    
    # Detect OS and open browser
    case "$(uname -s)" in
        Darwin)
            open "$html_index"
            ;;
        Linux)
            if command -v xdg-open &> /dev/null; then
                xdg-open "$html_index"
            elif command -v firefox &> /dev/null; then
                firefox "$html_index"
            else
                print_error "Could not find a way to open browser. Open manually: $html_index"
            fi
            ;;
        CYGWIN*|MINGW*|MSYS*)
            start "$html_index"
            ;;
        *)
            print_error "Unknown OS. Open manually: $html_index"
            ;;
    esac
}

# Parse arguments
CLEAN=false
OPEN=false
QUIET=false
CHECK_ONLY=false

while [[ $# -gt 0 ]]; do
    case $1 in
        -h|--help)
            show_help
            exit 0
            ;;
        -c|--clean)
            CLEAN=true
            shift
            ;;
        -o|--open)
            OPEN=true
            shift
            ;;
        -q|--quiet)
            QUIET=true
            shift
            ;;
        --check)
            CHECK_ONLY=true
            shift
            ;;
        *)
            print_error "Unknown option: $1"
            show_help
            exit 1
            ;;
    esac
done

# Execute based on options
if [ "$CHECK_ONLY" = true ]; then
    check_doxygen
    check_graphviz
    print_info "Doxygen is installed and ready."
    doxygen --version
    exit 0
fi

if [ "$CLEAN" = true ]; then
    clean_docs
    exit 0
fi

generate_docs $QUIET

if [ "$OPEN" = true ]; then
    open_docs
fi
