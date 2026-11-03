#!/bin/sh
set -eu

# Explicit cross compiler wrapper for the direct C++ owner.  The build system
# only enables cross-target native code when this wrapper is supplied through
# VJ_DIRECT_CXX_COMPILER; the default Linux cross build remains fail-closed.
exec zig c++ -target x86_64-linux-gnu "$@"
