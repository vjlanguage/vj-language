#!/bin/bash
# install-local.sh - Repo-local helper to symlink the checkout-built VJ binary into ~/.local/bin

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../lib/artifacts/require_root.sh"

VJ_ROOT="$(cd "$(dirname "$0")/../../" && pwd)"
VJ_BIN="$VJ_ROOT/$VJ_ARTIFACT_ROOT/bin/vj"
INSTALL_DIR="$HOME/.local/bin"
INSTALL_PATH="$INSTALL_DIR/vj"
EXPECTED_VERSION_LINE=""

fail_prereq() {
    echo "Error: repo-dev helper prerequisite failed." >&2
    echo "$1" >&2
    echo "This failure is on the source-checkout helper path, not the public release install path." >&2
    echo "For public release installs, use the unpacked <release-identity>/bin/vj bundle path described in docs/project/RELEASE.md#unpack-and-run-install-mode-decision." >&2
    exit 1
}

verify_installed_helper_binary() {
    if ! installed_version_output="$("$INSTALL_PATH" --version)"; then
        fail_prereq "Installed helper target at $INSTALL_PATH failed '--version' after link creation. Remove the link, rebuild this checkout with: zig build, and re-run this repo-dev helper."
    fi

    installed_version_line="${installed_version_output%%$'\n'*}"
    if [ "$installed_version_line" != "$EXPECTED_VERSION_LINE" ]; then
        fail_prereq "Installed helper target at $INSTALL_PATH reported version '$installed_version_line' but this checkout built '$EXPECTED_VERSION_LINE'. Remove the stale link, rebuild this checkout with: zig build, and re-run this repo-dev helper."
    fi

    echo "Verified helper-owned install target: $installed_version_line"
}

check_existing_install_owner() {
    if [ ! -e "$INSTALL_PATH" ] && [ ! -L "$INSTALL_PATH" ]; then
        return 0
    fi

    if [ -L "$INSTALL_PATH" ]; then
        existing_target="$(readlink "$INSTALL_PATH")"
        if [ "$existing_target" = "$VJ_BIN" ]; then
            echo "Replacing existing repo-dev helper symlink: $INSTALL_PATH -> $existing_target"
            return 0
        fi
        fail_prereq "Refusing to replace existing symlink at $INSTALL_PATH because it points to $existing_target instead of this checkout-built binary $VJ_BIN. Treat that path as an incompatible prerelease leftover and remove or rename it manually before re-running this repo-dev helper."
    fi

    fail_prereq "Refusing to replace existing non-symlink at $INSTALL_PATH. This repo-dev helper only upgrades the symlink it already owns to $VJ_BIN; treat the existing path as an incompatible prerelease leftover, inspect it, and remove or rename it manually before re-running."
}

echo "=== VJ Language Repo-Local Helper (Not Public Release Installer) ==="
echo ""
echo "This helper only symlinks the checkout-built $VJ_ARTIFACT_ROOT/bin/vj into ~/.local/bin."
echo ""

# Check if binary exists and is runnable before mutating PATH links.
if [ ! -e "$VJ_BIN" ]; then
    if ! command -v zig >/dev/null 2>&1; then
        fail_prereq "Missing checkout-built binary at $VJ_BIN, and Zig is not available on PATH. Install Zig 0.16.0+ and then run: zig build"
    fi
    fail_prereq "Missing checkout-built binary at $VJ_BIN. Build this checkout first with: zig build"
fi

if [ ! -x "$VJ_BIN" ]; then
    fail_prereq "Checkout-built binary exists but is not executable: $VJ_BIN. Rebuild this checkout with: zig build"
fi

if ! version_output="$("$VJ_BIN" --version)"; then
    fail_prereq "Checkout-built binary failed the required '--version' smoke check at $VJ_BIN. Rebuild this checkout with: zig build"
fi

version_line="${version_output%%$'\n'*}"
EXPECTED_VERSION_LINE="$version_line"
echo "Verified checkout-built binary: $version_line"

# Create ~/.local/bin if needed
if [ ! -d "$INSTALL_DIR" ]; then
    echo "Creating $INSTALL_DIR..."
    mkdir -p "$INSTALL_DIR"
fi

check_existing_install_owner

# Remove existing link/file if present
if [ -L "$INSTALL_PATH" ] || [ -f "$INSTALL_PATH" ]; then
    echo "Removing existing $INSTALL_PATH..."
    rm -f "$INSTALL_PATH"
fi

# Create symlink
echo "Creating symlink: $INSTALL_PATH -> $VJ_BIN"
ln -s "$VJ_BIN" "$INSTALL_PATH"

verify_installed_helper_binary

# Check if ~/.local/bin is in PATH
if [[ ":$PATH:" != *":$INSTALL_DIR:"* ]]; then
    echo ""
    echo "✓ Repo-dev helper link installed successfully."
    echo ""
    echo "⚠ $INSTALL_DIR is not in your PATH."
    echo "  Direct helper-owned version check succeeded: $INSTALL_PATH --version -> $EXPECTED_VERSION_LINE"
    echo ""
    echo "Add this to your ~/.zshrc or ~/.bashrc:"
    echo '  export PATH="$HOME/.local/bin:$PATH"'
    echo ""
    echo "Then run: source ~/.zshrc"
else
    resolved_vj="$(command -v vj || true)"
    echo ""
    if [ "$resolved_vj" = "$INSTALL_PATH" ]; then
        if ! path_version_output="$(vj --version)"; then
            fail_prereq "PATH resolves 'vj' to $resolved_vj, but that command failed '--version' after helper install. Inspect your shell PATH, remove stale wrappers, and re-run this repo-dev helper."
        fi

        path_version_line="${path_version_output%%$'\n'*}"
        if [ "$path_version_line" != "$EXPECTED_VERSION_LINE" ]; then
            fail_prereq "PATH resolves 'vj' to $resolved_vj, but it reported version '$path_version_line' instead of this checkout-built '$EXPECTED_VERSION_LINE'. Inspect PATH ordering or stale shell wrappers before re-running this repo-dev helper."
        fi

        echo "✓ Installation successful!"
        echo ""
        echo "PATH resolves vj to the helper-owned link: $resolved_vj"
        echo "Verified PATH command version: $path_version_line"
        echo ""
        echo "This remains a source-checkout helper, not a public release install mode."
        echo "To remove this repo-dev helper later, run:"
        echo "  rm -f \"$INSTALL_PATH\""
        echo ""
        echo "You can now run VJ from anywhere:"
        echo "  vj examples/tutorial/01HelloWorld.vj"
        echo "  vj --help"
    else
        echo "✓ Repo-dev helper link installed successfully."
        echo ""
        echo "⚠ PATH resolves 'vj' to a different command: ${resolved_vj:-<not found>}"
        echo "  Direct helper-owned version check succeeded: $INSTALL_PATH --version -> $EXPECTED_VERSION_LINE"
        echo "  Adjust PATH ordering or call $INSTALL_PATH directly if you want this checkout helper to be the active 'vj' command."
    fi
fi
