# LLVM Configuration Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Scope: source and developer builds only.** `LLVM_CONFIG`, `.env`, PATH,
> Homebrew, and system-package examples configure a checkout that is building
> VJ. They are not installation requirements for a formal portable VJ release.
> A promoted release must carry a dependency-closed LLVM runtime and work on a
> clean supported host without a developer toolchain. See
> [`vj-release-distribution-architecture-plan-2026-07-18.md`](../plan/vj-release-distribution-architecture-plan-2026-07-18.md).

This guide explains how VJ's build system detects and configures LLVM for native code generation.

## Detection Priority

The build system searches for LLVM in the following order (highest to lowest priority):

### 1. **LLVM_CONFIG Environment Variable** (Highest Priority)

Explicitly specify the path to `llvm-config` via environment variable:

```bash
# Option A: Inline
export LLVM_CONFIG=/custom/path/to/llvm-config
zig build

# Option B: One-liner
LLVM_CONFIG=/opt/llvm-19/bin/llvm-config zig build

# Example: Using Homebrew LLVM on macOS
export LLVM_CONFIG=/usr/local/Cellar/llvm/21.1.8/bin/llvm-config
zig build vjc
```

**When to use:**
- Multiple LLVM versions installed
- Custom LLVM installation in non-standard location
- Testing against a specific LLVM version
- CI/CD pipelines with explicit dependencies

### 1.5. **LLVM_CONFIG from .env File** (Project-Specific Configuration)

Create a `.env` file in your project root for project-specific configuration:

```bash
# .env file example
LLVM_CONFIG=/opt/custom/llvm/bin/llvm-config
```

The build system automatically loads `.env` files if present. This is useful for:
- **Team consistency**: Share LLVM paths across team members
- **Per-project configuration**: Different projects can use different LLVM versions
- **No shell modification**: Avoid changing ~/.zshrc or ~/.bashrc
- **CI/CD flexibility**: Easy to override in different environments

**Priority note:** Environment variables (Priority 1) override `.env` file values, so you can still use `export LLVM_CONFIG=...` to temporarily override the `.env` file.

```bash
# Project uses .env file with LLVM 19
cat .env
# LLVM_CONFIG=/usr/bin/llvm-config-19

# Build with .env file setting
zig build  # Uses LLVM 19 from .env

# Temporarily override for testing
LLVM_CONFIG=/usr/bin/llvm-config-21 zig build  # Uses LLVM 21
```

**Example .env file:**
```bash
# VJ Language LLVM Configuration
# This file is loaded automatically by the build system

# macOS Homebrew Intel
LLVM_CONFIG=/usr/local/opt/llvm/bin/llvm-config

# macOS Homebrew ARM64
# LLVM_CONFIG=/opt/homebrew/opt/llvm/bin/llvm-config

# Linux (Ubuntu/Debian) - LLVM 19
# LLVM_CONFIG=/usr/bin/llvm-config-19

# Custom installation
# LLVM_CONFIG=/opt/my-llvm/bin/llvm-config
```

**Note:** Add `.env` to your `.gitignore` if it contains machine-specific paths. Use `.env.example` for team templates (see below).

### 2. **PATH Environment Variable** (Medium Priority)

Add LLVM's bin directory to your PATH:

```bash
# Option B: Add to PATH
export PATH=/opt/llvm-19/bin:$PATH
zig build

# Or in ~/.zshrc / ~/.bashrc (persistent)
export PATH="/opt/homebrew/opt/llvm/bin:$PATH"

# Then run
zig build vjc
```

**When to use:**
- Want `llvm-config` and other LLVM tools available globally
- Standard workflow for most developers
- Works seamlessly with shell environment

**Example for Homebrew LLVM (macOS):**
```bash
# Intel Mac
echo 'export PATH="/usr/local/opt/llvm/bin:$PATH"' >> ~/.zshrc

# Apple Silicon Mac
echo 'export PATH="/opt/homebrew/opt/llvm/bin:$PATH"' >> ~/.zshrc

source ~/.zshrc
zig build
```

### 3. **Common Installation Paths** (Fallback)

The build system automatically searches these locations:

```
macOS (Homebrew):
  ✓ /usr/local/Cellar/llvm/21.1.8/bin/llvm-config  (Intel - versioned)
  ✓ /opt/homebrew/bin/llvm-config                  (ARM64)
  ✓ /opt/homebrew/opt/llvm/bin/llvm-config         (ARM64 - alt)
  ✓ /usr/local/opt/llvm/bin/llvm-config            (Intel)

Linux (APT/DNF/Pacman):
  ✓ /usr/bin/llvm-config                           (System default)
  ✓ /usr/bin/llvm-config-19                        (Ubuntu/Debian LLVM 19)
  ✓ /usr/bin/llvm-config-18                        (Ubuntu/Debian LLVM 18)
  ✓ /usr/bin/llvm-config-17                        (Ubuntu/Debian LLVM 17)

Custom:
  ✓ /usr/local/bin/llvm-config                     (Local installation)
```

**No configuration needed** - just install LLVM and build!

## Installation Examples

### macOS (Homebrew)

```bash
# Install LLVM
brew install llvm

# Option 1: Use auto-detection (no config needed)
zig build

# Option 2: Add to PATH for tools access
echo 'export PATH="/opt/homebrew/opt/llvm/bin:$PATH"' >> ~/.zshrc
source ~/.zshrc
zig build
```

### Ubuntu/Debian

```bash
# Install LLVM (choose version: 17, 18, or 19)
sudo apt update
sudo apt install llvm-19 llvm-19-dev libllvm19

# Option 1: Auto-detection (already in /usr/bin)
zig build

# Option 2: Specify version explicitly
export LLVM_CONFIG=/usr/bin/llvm-config-19
zig build
```

### Arch Linux

```bash
# Install LLVM
sudo pacman -S llvm

# Auto-detection works out of the box
zig build
```

### Fedora/RHEL

```bash
# Install LLVM
sudo dnf install llvm llvm-devel

# Auto-detection works
zig build
```

### From Source

```bash
# Build LLVM from source
git clone https://github.com/llvm/llvm-project.git
cd llvm-project
mkdir build && cd build
cmake -DCMAKE_INSTALL_PREFIX=/opt/llvm-custom ../llvm
make -j$(nproc)
sudo make install

# Use custom installation
export LLVM_CONFIG=/opt/llvm-custom/bin/llvm-config
cd /path/to/vj
zig build
```

## Verification

Check which LLVM installation is being used:

```bash
# See detection output
zig build vjc 2>&1 | grep "Found LLVM"

# Expected output (example):
# ✓ Found LLVM 21.1.8 at /usr/local/Cellar/llvm/21.1.8/bin/llvm-config
#   Include: /usr/local/Cellar/llvm/21.1.8/include
#   Library: /usr/local/Cellar/llvm/21.1.8/lib
```

## Testing Different Configurations

```bash
# Test with explicit path
LLVM_CONFIG=/usr/bin/llvm-config-19 zig build

# Test with PATH
PATH=/opt/llvm-18/bin:$PATH zig build

# Test with auto-detection
zig build

# Verify cross-compilation works
$VJ_ARTIFACT_ROOT/bin/vjc --target x86_64-linux --emit-llvm example.vj -o test.ll
grep "target triple" test.ll
```

## Troubleshooting

### LLVM Not Found

If you see an LLVM native-codegen-unavailable message, native emission commands
will reject assembly, LLVM IR, object, and executable output.

**Solutions:**

1. **Check if LLVM is installed:**
   ```bash
   # macOS
   brew list llvm
   
   # Ubuntu/Debian
   dpkg -l | grep llvm
   
   # Arch
   pacman -Q llvm
   ```

2. **Find llvm-config manually:**
   ```bash
   find /usr -name llvm-config 2>/dev/null
   find /opt -name llvm-config 2>/dev/null
   ```

3. **Use explicit path:**
   ```bash
   export LLVM_CONFIG=$(find /usr -name llvm-config 2>/dev/null | head -1)
   zig build
   ```

### Multiple LLVM Versions

If multiple versions are installed:

```bash
# List all versions
ls /usr/bin/llvm-config*

# Choose specific version
export LLVM_CONFIG=/usr/bin/llvm-config-19
zig build
```

### Version Mismatch

**Minimum LLVM version:** 17.0.0  
**Recommended:** 19.0.0 or later

Check your version:
```bash
llvm-config --version  # or
/path/to/llvm-config --version
```

### Permission Issues

If you get permission denied:
```bash
# Check permissions
ls -l /path/to/llvm-config

# Should be executable
chmod +x /path/to/llvm-config  # if needed
```

## CI/CD Configuration

### GitHub Actions

```yaml
- name: Install LLVM
  run: |
    sudo apt update
    sudo apt install llvm-19 llvm-19-dev libllvm19
    
- name: Build VJ
  run: |
    export LLVM_CONFIG=/usr/bin/llvm-config-19
    zig build
```

### Docker

```dockerfile
FROM ubuntu:24.04

RUN apt update && apt install -y \
    llvm-19 llvm-19-dev libllvm19 \
    build-essential

ENV LLVM_CONFIG=/usr/bin/llvm-config-19

COPY . /workspace
WORKDIR /workspace
RUN zig build
```

## .env File Best Practices

### Template for Teams: .env.example

Create a `.env.example` file (committed to git) with template values:

```bash
# .env.example - Template for team members
# Copy this to .env and adjust paths for your system

# macOS Homebrew Intel
# LLVM_CONFIG=/usr/local/opt/llvm/bin/llvm-config

# macOS Homebrew ARM64
# LLVM_CONFIG=/opt/homebrew/opt/llvm/bin/llvm-config

# Linux (Ubuntu/Debian) - LLVM 19
# LLVM_CONFIG=/usr/bin/llvm-config-19

# Custom installation
# LLVM_CONFIG=/path/to/your/llvm-config
```

Team members copy and customize:
```bash
cp .env.example .env
# Edit .env with your specific paths
```

### Git Configuration

Add `.env` to your `.gitignore` to avoid committing machine-specific paths:

```bash
# .gitignore
.env           # Machine-specific configuration
.env.local     # Local overrides
```

Keep `.env.example` in version control as a template.

### Environment Variable Override

Since environment variables have higher priority than `.env` files, you can:

```bash
# Use .env file by default
zig build

# Override for specific build
LLVM_CONFIG=/other/llvm/bin/llvm-config zig build

# Override for testing different LLVM versions
LLVM_CONFIG=/usr/bin/llvm-config-21 zig build test
```

### Using with direnv (Optional)

For automatic environment loading when entering the directory, use [direnv](https://direnv.net/):

```bash
# Install direnv (macOS)
brew install direnv

# Add to ~/.zshrc
eval "$(direnv hook zsh)"

# Create .envrc (direnv config)
echo 'dotenv' > .envrc

# Allow direnv to load .env
direnv allow
```

Now `.env` variables are loaded automatically when you `cd` into the project.

**Note:** The build system has native `.env` support, so direnv is optional. It's useful if you want the variables available in your shell for other tools.

## Summary

**Recommended approach for most users:**
- Install LLVM via system package manager
- Let VJ auto-detect (Priority 3)
- Works without any configuration

**For project-based configuration:**
- Create `.env` file in project root (Priority 1.5)
- Commit `.env.example` as template for team
- Keeps configuration consistent across environments

**For advanced users:**
- Use `LLVM_CONFIG` env var for explicit control (Priority 1)
- Add to PATH for tool access (Priority 2)

**Priority order:**
1. 🔥 `LLVM_CONFIG` environment variable (explicit override - highest)
2. 📄 `LLVM_CONFIG` from `.env` file (project-specific configuration)
3. 🔍 `PATH` environment variable (shell integration)
4. 📂 Common installation paths (automatic detection)
