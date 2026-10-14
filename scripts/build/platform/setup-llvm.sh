#!/bin/bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# VJ Language - LLVM Setup Script
# Automatically installs LLVM and verifies installation

set -e

echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "  VJ Language - LLVM Setup for Native Code Generation"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo ""

# Color output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

info() {
    echo -e "${BLUE}ℹ${NC} $1"
}

success() {
    echo -e "${GREEN}✅${NC} $1"
}

warning() {
    echo -e "${YELLOW}⚠${NC} $1"
}

error() {
    echo -e "${RED}❌${NC} $1"
}

# Check if LLVM is already installed
info "Checking for existing LLVM installation..."

LLVM_CONFIG=""
LLVM_PATHS=(
    "/opt/homebrew/bin/llvm-config"              # macOS ARM64
    "/opt/homebrew/opt/llvm/bin/llvm-config"     # macOS ARM64 (alt)
    "/usr/local/opt/llvm/bin/llvm-config"        # macOS Intel
    "/usr/bin/llvm-config"                        # Linux
    "/usr/bin/llvm-config-17"                     # Linux LLVM 17
    "/usr/bin/llvm-config-18"                     # Linux LLVM 18
)

for path in "${LLVM_PATHS[@]}"; do
    if [[ -f "$path" ]]; then
        LLVM_CONFIG="$path"
        break
    fi
done

if [[ -n "$LLVM_CONFIG" ]]; then
    LLVM_VERSION=$("$LLVM_CONFIG" --version 2>/dev/null || echo "unknown")
    success "LLVM already installed: $LLVM_VERSION"
    success "Location: $LLVM_CONFIG"
    
    echo ""
    info "LLVM Configuration:"
    echo "  Version:     $LLVM_VERSION"
    echo "  Include dir: $($LLVM_CONFIG --includedir)"
    echo "  Library dir: $($LLVM_CONFIG --libdir)"
    echo "  C++ flags:   $($LLVM_CONFIG --cxxflags | head -c 60)..."
    
    echo ""
    warning "LLVM already installed. To reinstall, run:"
    if [[ "$OSTYPE" == "darwin"* ]]; then
        echo "    brew reinstall llvm"
    else
        echo "    sudo apt reinstall llvm-17 llvm-17-dev  # Ubuntu/Debian"
        echo "    sudo dnf reinstall llvm-devel            # Fedora/RHEL"
    fi
    echo ""
    info "To enable LLVM in VJ build, see: docs/LLVM_SETUP.md"
    exit 0
fi

warning "LLVM not found. Installing..."
echo ""

# Detect OS and install
if [[ "$OSTYPE" == "darwin"* ]]; then
    # macOS
    info "Platform: macOS detected"
    
    # Check for Homebrew
    if ! command -v brew &> /dev/null; then
        error "Homebrew not found!"
        echo ""
        echo "Please install Homebrew first:"
        echo "  /bin/bash -c \"\$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)\""
        echo ""
        echo "Then run this script again."
        exit 1
    fi
    
    info "Installing LLVM via Homebrew..."
    echo ""
    
    brew install llvm
    
    # Detect installed location
    if [[ -f "/opt/homebrew/bin/llvm-config" ]]; then
        LLVM_CONFIG="/opt/homebrew/bin/llvm-config"
    elif [[ -f "/opt/homebrew/opt/llvm/bin/llvm-config" ]]; then
        LLVM_CONFIG="/opt/homebrew/opt/llvm/bin/llvm-config"
    elif [[ -f "/usr/local/opt/llvm/bin/llvm-config" ]]; then
        LLVM_CONFIG="/usr/local/opt/llvm/bin/llvm-config"
    fi
    
elif [[ "$OSTYPE" == "linux-gnu"* ]]; then
    # Linux
    info "Platform: Linux detected"
    
    if command -v apt &> /dev/null; then
        # Debian/Ubuntu
        info "Package manager: apt"
        info "Installing LLVM 17..."
        echo ""
        
        sudo apt update
        sudo apt install -y llvm-17 llvm-17-dev libllvm17
        
        LLVM_CONFIG="/usr/bin/llvm-config-17"
        
    elif command -v dnf &> /dev/null; then
        # Fedora/RHEL
        info "Package manager: dnf"
        info "Installing LLVM..."
        echo ""
        
        sudo dnf install -y llvm-devel
        
        LLVM_CONFIG="/usr/bin/llvm-config"
        
    elif command -v pacman &> /dev/null; then
        # Arch Linux
        info "Package manager: pacman"
        info "Installing LLVM..."
        echo ""
        
        sudo pacman -S --noconfirm llvm
        
        LLVM_CONFIG="/usr/bin/llvm-config"
        
    else
        error "Unsupported package manager"
        echo ""
        echo "Please install LLVM manually:"
        echo "  - Ubuntu/Debian: sudo apt install llvm-17 llvm-17-dev"
        echo "  - Fedora/RHEL:   sudo dnf install llvm-devel"
        echo "  - Arch Linux:    sudo pacman -S llvm"
        exit 1
    fi
    
else
    error "Unsupported operating system: $OSTYPE"
    echo ""
    echo "Supported platforms:"
    echo "  - macOS (darwin*)"
    echo "  - Linux (linux-gnu*)"
    echo ""
    echo "For Windows, download LLVM from:"
    echo "  https://github.com/llvm/llvm-project/releases"
    exit 1
fi

# Verify installation
echo ""
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
info "Verifying LLVM installation..."

if [[ -n "$LLVM_CONFIG" ]] && command -v "$LLVM_CONFIG" &> /dev/null; then
    LLVM_VERSION=$("$LLVM_CONFIG" --version)
    LLVM_INCLUDE=$("$LLVM_CONFIG" --includedir)
    LLVM_LIBDIR=$("$LLVM_CONFIG" --libdir)
    
    echo ""
    success "LLVM installed successfully!"
    echo ""
    echo "  Version:     $LLVM_VERSION"
    echo "  Config tool: $LLVM_CONFIG"
    echo "  Include dir: $LLVM_INCLUDE"
    echo "  Library dir: $LLVM_LIBDIR"
    
    # Test if we can find LLVM headers
    if [[ -f "$LLVM_INCLUDE/llvm-c/Core.h" ]]; then
        success "LLVM C API headers found"
    else
        warning "LLVM C API headers not found at expected location"
    fi
    
    echo ""
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    success "Installation complete!"
    echo ""
    info "Next steps:"
    echo ""
    echo "  1. Update build.zig to enable LLVM support"
    echo "     See: ${BLUE}docs/LLVM_SETUP.md${NC} for detailed instructions"
    echo ""
    echo "  2. Add LLVM to your PATH (if needed):"
    if [[ "$OSTYPE" == "darwin"* ]]; then
        echo "     ${YELLOW}export PATH=\"$LLVM_LIBDIR/../bin:\$PATH\"${NC}"
        echo "     Add to ~/.zshrc or ~/.bash_profile"
    fi
    echo ""
    echo "  3. Rebuild VJ with LLVM support:"
    echo "     ${YELLOW}zig build${NC}"
    echo ""
    echo "  4. Test native code generation:"
    echo "     ${YELLOW}$VJ_ARTIFACT_ROOT/bin/vjc --emit-asm examples/tutorial/01HelloWorld.vj${NC}"
    echo "     ${YELLOW}$VJ_ARTIFACT_ROOT/bin/vjc --emit-llvm examples/tutorial/01HelloWorld.vj${NC}"
    echo ""
    echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
    
else
    error "Installation verification failed!"
    echo ""
    echo "LLVM was installed but llvm-config cannot be found."
    echo "Please check your installation manually."
    exit 1
fi
