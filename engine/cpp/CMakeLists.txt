cmake_minimum_required(VERSION 3.25)

project(vj_cpp_retired LANGUAGES C CXX)

# The historical standalone CMake strategy matrix is retired. The supported
# product is assembled only by the guarded Zig build, which owns the
# component-runtime source graph and release contract.
message(FATAL_ERROR
    "The standalone engine/cpp CMake build is retired; use "
    "scripts/maintenance/vj_build.sh for the component-runtime product")
