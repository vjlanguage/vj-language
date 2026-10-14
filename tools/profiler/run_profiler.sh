#!/bin/bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
#
# vjlanguage Profiler Integration Script
#
# This script provides integration with various profiling tools:
# - macOS: Instruments, sample, dtrace
# - Linux: perf, valgrind (callgrind), gprof
# - Cross-platform: built-in VJ profiler
#
# Usage:
#   ./run_profiler.sh [options] <executable> [args...]
#
# Options:
#   -t, --tool <tool>     Profiling tool to use (auto, vj, perf, instruments, sample, callgrind, gprof)
#   -o, --output <file>   Output file for profiling data
#   -f, --format <fmt>    Output format (text, json, csv, flamegraph)
#   -d, --duration <sec>  Duration for sampling profilers
#   -h, --help            Show this help message
#

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Default values
TOOL="auto"
OUTPUT=""
FORMAT="text"
DURATION=30

# Helper functions
info() {
    echo -e "${BLUE}[INFO]${NC} $1"
}

success() {
    echo -e "${GREEN}[SUCCESS]${NC} $1"
}

warn() {
    echo -e "${YELLOW}[WARN]${NC} $1"
}

error() {
    echo -e "${RED}[ERROR]${NC} $1" >&2
}

usage() {
    cat << EOF
vjlanguage Profiler Integration Script

Usage:
    $(basename "$0") [options] <executable> [args...]
    $(basename "$0") [options] --build   # Build with profiling enabled

Options:
    -t, --tool <tool>     Profiling tool to use:
                          auto       - Auto-detect best tool for platform
                          vj         - Built-in VJ profiler (lightweight)
                          perf       - Linux perf (sampling)
                          instruments - macOS Instruments (comprehensive)
                          sample     - macOS sample (quick)
                          callgrind  - Valgrind callgrind (detailed)
                          gprof      - GNU profiler
    -o, --output <file>   Output file for profiling data
    -f, --format <fmt>    Output format: text, json, csv, flamegraph
    -d, --duration <sec>  Duration for sampling profilers (default: 30)
    --build               Build the project with profiling support
    -h, --help            Show this help message

Examples:
    # Profile with auto-detected tool
    $(basename "$0") $VJ_ARTIFACT_ROOT/bin/vj examples/hello.vj

    # Profile with perf and generate flamegraph
    $(basename "$0") -t perf -f flamegraph -o profile.svg $VJ_ARTIFACT_ROOT/bin/vj examples/test.vj

    # Quick sample on macOS
    $(basename "$0") -t sample -d 5 $VJ_ARTIFACT_ROOT/bin/vj examples/benchmark.vj

    # Build with profiling support
    $(basename "$0") --build

Environment Variables:
    VJ_PROFILE_LEVEL      Set profiling detail level (1-3, default: 2)
    VJ_PROFILE_OUTPUT     Default output file
    VJ_PROFILE_FORMAT     Default output format

EOF
}

# Check if a command exists
command_exists() {
    command -v "$1" >/dev/null 2>&1
}

# Detect the best profiling tool for this platform
detect_tool() {
    case "$(uname -s)" in
        Darwin)
            if command_exists instruments; then
                echo "instruments"
            elif command_exists sample; then
                echo "sample"
            else
                echo "vj"
            fi
            ;;
        Linux)
            if command_exists perf; then
                echo "perf"
            elif command_exists valgrind; then
                echo "callgrind"
            else
                echo "vj"
            fi
            ;;
        *)
            echo "vj"
            ;;
    esac
}

# Build with profiling support
build_with_profiling() {
    info "Building with profiling support..."
    cd "$PROJECT_ROOT"
    
    # Build with debug info and optimization
    "$PROJECT_ROOT/scripts/maintenance/vj_build.sh" -Doptimize=ReleaseSafe
    
    success "Build complete: $VJ_ARTIFACT_ROOT/bin/vj"
}

# Run with built-in VJ profiler
run_vj_profiler() {
    local exe="$1"
    shift
    
    info "Running with VJ built-in profiler..."
    
    # Set environment to enable profiling output
    export VJ_PROFILER_ENABLED=1
    
    if [ -n "$OUTPUT" ]; then
        export VJ_PROFILE_OUTPUT="$OUTPUT"
    fi
    
    # The VJ executable owns the language-level profile lifecycle. Calling
    # `run` here only executes the program and cannot emit a profile report.
    # Translate the documented `vj run <file>` form to the real `vj profile`
    # entrypoint so a successful command always produces observable evidence.
    if [ "$(basename "$exe")" = "vj" ] && [ "${1:-}" = "run" ]; then
        shift
        if [ -n "$OUTPUT" ]; then
            "$exe" profile "$@" > "$OUTPUT"
        else
            "$exe" profile "$@"
        fi
    elif [ -n "$OUTPUT" ]; then
        "$exe" "$@" > "$OUTPUT"
    else
        "$exe" "$@"
    fi

    success "Profiling complete"
}

# Run with Linux perf
run_perf() {
    local exe="$1"
    shift
    local args="$@"
    
    if ! command_exists perf; then
        error "perf not found. Install with: sudo apt install linux-tools-common"
        exit 1
    fi
    
    local perf_data="${OUTPUT:-perf.data}"
    
    info "Running with perf (duration: ${DURATION}s)..."
    
    # Record performance data
    perf record -g -o "$perf_data" "$exe" $args &
    local pid=$!
    
    # Wait for specified duration or until program exits
    sleep "$DURATION" 2>/dev/null || wait $pid
    
    # Kill if still running
    kill $pid 2>/dev/null || true
    wait $pid 2>/dev/null || true
    
    info "Generating report..."
    
    case "$FORMAT" in
        flamegraph)
            if command_exists flamegraph.pl; then
                perf script -i "$perf_data" | stackcollapse-perf.pl | flamegraph.pl > "${OUTPUT:-flamegraph.svg}"
                success "Flamegraph saved to ${OUTPUT:-flamegraph.svg}"
            else
                warn "flamegraph.pl not found, generating text report"
                perf report -i "$perf_data" --stdio > "${OUTPUT:-perf.txt}"
            fi
            ;;
        text|*)
            perf report -i "$perf_data" --stdio > "${OUTPUT:-perf.txt}"
            success "Report saved to ${OUTPUT:-perf.txt}"
            ;;
    esac
}

# Run with macOS Instruments
run_instruments() {
    local exe="$1"
    shift
    local args="$@"
    
    if ! command_exists instruments; then
        error "Instruments not found. Install Xcode Command Line Tools."
        exit 1
    fi
    
    local trace_file="${OUTPUT:-profile.trace}"
    
    info "Running with Instruments Time Profiler..."
    
    # Run Time Profiler template
    instruments -t "Time Profiler" -D "$trace_file" -l "$((DURATION * 1000))" "$exe" $args || true
    
    success "Trace saved to $trace_file"
    info "Open with: open '$trace_file'"
}

# Run with macOS sample
run_sample() {
    local exe="$1"
    shift
    local args="$@"
    
    if ! command_exists sample; then
        error "sample not found"
        exit 1
    fi
    
    info "Running with sample (duration: ${DURATION}s)..."
    
    # Start the executable in background
    "$exe" $args &
    local pid=$!
    
    sleep 0.5  # Give it time to start
    
    # Sample the process
    sample $pid "$DURATION" -f "${OUTPUT:-sample.txt}" || true
    
    # Kill if still running
    kill $pid 2>/dev/null || true
    wait $pid 2>/dev/null || true
    
    success "Sample saved to ${OUTPUT:-sample.txt}"
}

# Run with Valgrind callgrind
run_callgrind() {
    local exe="$1"
    shift
    local args="$@"
    
    if ! command_exists valgrind; then
        error "Valgrind not found. Install with: brew install valgrind (macOS) or apt install valgrind (Linux)"
        exit 1
    fi
    
    local callgrind_out="${OUTPUT:-callgrind.out}"
    
    info "Running with Valgrind Callgrind (this may take a while)..."
    
    valgrind --tool=callgrind --callgrind-out-file="$callgrind_out" "$exe" $args
    
    success "Callgrind output saved to $callgrind_out"
    
    if command_exists callgrind_annotate; then
        callgrind_annotate "$callgrind_out" > "${callgrind_out}.txt"
        info "Annotated output: ${callgrind_out}.txt"
    fi
    
    if command_exists kcachegrind; then
        info "View with: kcachegrind '$callgrind_out'"
    elif command_exists qcachegrind; then
        info "View with: qcachegrind '$callgrind_out'"
    fi
}

# Run with gprof
run_gprof() {
    local exe="$1"
    shift
    local args="$@"
    
    if ! command_exists gprof; then
        error "gprof not found"
        exit 1
    fi
    
    info "Running program..."
    "$exe" $args
    
    if [ -f "gmon.out" ]; then
        info "Generating gprof report..."
        gprof "$exe" gmon.out > "${OUTPUT:-gprof.txt}"
        success "Report saved to ${OUTPUT:-gprof.txt}"
    else
        error "gmon.out not generated. Ensure executable was built with -pg flag."
        exit 1
    fi
}

# Parse arguments
BUILD_ONLY=false
EXECUTABLE=""
EXTRA_ARGS=""

while [[ $# -gt 0 ]]; do
    case $1 in
        -t|--tool)
            TOOL="$2"
            shift 2
            ;;
        -o|--output)
            OUTPUT="$2"
            shift 2
            ;;
        -f|--format)
            FORMAT="$2"
            shift 2
            ;;
        -d|--duration)
            DURATION="$2"
            shift 2
            ;;
        --build)
            BUILD_ONLY=true
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        -*)
            error "Unknown option: $1"
            usage
            exit 1
            ;;
        *)
            EXECUTABLE="$1"
            shift
            EXTRA_ARGS="$@"
            break
            ;;
    esac
done

# Handle build-only mode
if [ "$BUILD_ONLY" = true ]; then
    build_with_profiling
    exit 0
fi

# Validate executable
if [ -z "$EXECUTABLE" ]; then
    error "No executable specified"
    usage
    exit 1
fi

if [ ! -x "$EXECUTABLE" ]; then
    error "Executable not found or not executable: $EXECUTABLE"
    exit 1
fi

# Auto-detect tool if needed
if [ "$TOOL" = "auto" ]; then
    TOOL=$(detect_tool)
    info "Auto-detected profiling tool: $TOOL"
fi

# Run the selected profiler
case "$TOOL" in
    vj)
        run_vj_profiler "$EXECUTABLE" $EXTRA_ARGS
        ;;
    perf)
        run_perf "$EXECUTABLE" $EXTRA_ARGS
        ;;
    instruments)
        run_instruments "$EXECUTABLE" $EXTRA_ARGS
        ;;
    sample)
        run_sample "$EXECUTABLE" $EXTRA_ARGS
        ;;
    callgrind)
        run_callgrind "$EXECUTABLE" $EXTRA_ARGS
        ;;
    gprof)
        run_gprof "$EXECUTABLE" $EXTRA_ARGS
        ;;
    *)
        error "Unknown profiling tool: $TOOL"
        usage
        exit 1
        ;;
esac
