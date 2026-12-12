cmake_minimum_required(VERSION 3.25)
project(vj_cpp_direct_code LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(../cmake/DirectCodeOwner.cmake)
# The maintained product needs executable memory and the component baseline
# owner only. Historical continuation compilation is not part of this graph;
# its source remains available to its separate owner and historical tests.
include(CheckCXXSourceCompiles)
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
    set(VJ_DIRECT_PROCESSOR "${CMAKE_OSX_ARCHITECTURES}")
else()
    set(VJ_DIRECT_PROCESSOR "${CMAKE_SYSTEM_PROCESSOR}")
endif()
if(VJ_DIRECT_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    set(VJ_COMPONENT_BASELINE_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../src/component_baseline_x86.cpp")
    set(VJ_DIRECT_COMPILER_ISA "__x86_64__")
elseif(VJ_DIRECT_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    set(VJ_COMPONENT_BASELINE_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../src/component_baseline_code.cpp")
    set(VJ_DIRECT_COMPILER_ISA "__aarch64__")
else()
    message(FATAL_ERROR "Unsupported direct-code processor: ${VJ_DIRECT_PROCESSOR}")
endif()
# Recheck even when a compiler wrapper changes behind the same cached path.
unset(VJ_DIRECT_COMPILER_MATCHES_PROCESSOR CACHE)
check_cxx_source_compiles("
#if !defined(${VJ_DIRECT_COMPILER_ISA})
#error Direct-code compiler ISA disagrees with selected processor
#endif
int main() { return 0; }
" VJ_DIRECT_COMPILER_MATCHES_PROCESSOR)
if(NOT VJ_DIRECT_COMPILER_MATCHES_PROCESSOR)
    message(FATAL_ERROR "Direct-code compiler ISA disagrees with processor ${VJ_DIRECT_PROCESSOR}")
endif()
vj_add_component_code_owner()
include("${CMAKE_CURRENT_BINARY_DIR}/vj_direct_input_dependencies.cmake" OPTIONAL)
if(VJ_DIRECT_TRAP_UNDEFINED)
    target_compile_options(vj_cpp_direct_code_memory PRIVATE -fsanitize=undefined -fsanitize-trap=undefined)
endif()
if(VJ_DIRECT_SANITIZERS)
    target_compile_options(vj_cpp_direct_code_memory PRIVATE "-fsanitize=${VJ_DIRECT_SANITIZERS}" -fno-omit-frame-pointer)
endif()
