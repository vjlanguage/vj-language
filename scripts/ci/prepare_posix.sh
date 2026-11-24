#!/usr/bin/env bash
# Prepare the dependencies required by the standard Linux/macOS CI lanes.
# Windows is intentionally outside the current CI validation standard.

set -euo pipefail

case "$(uname -s)-$(uname -m)" in
    Linux-x86_64)
        sudo apt-get update -qq
        sudo apt-get install -y clang libc++-dev libc++abi-dev libicu-dev libgl1-mesa-dev libx11-dev libxcursor-dev libxinerama-dev libxi-dev libxrandr-dev
        target=linux-x86_64
        ;;
    Darwin-arm64)
        target=macos-aarch64
        ;;
    Darwin-x86_64)
        target=macos-x86_64
        ;;
    *)
        echo "unsupported hosted POSIX runner: $(uname -s)-$(uname -m)" >&2
        exit 1
        ;;
esac

bash scripts/build/release/build_vendor_archives.sh "$target"
