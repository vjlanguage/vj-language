cmake_minimum_required(VERSION 3.25)
project(vj_cpp_direct_code LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(../cmake/DirectCodeOwner.cmake)
# The maintained product needs executable memory and the component baseline
# owner only. Historical continuation compilation is not part of this graph;
# its source remains available to its separate owner and historical tests.
vj_add_component_code_owner()
if(VJ_DIRECT_TRAP_UNDEFINED)
    target_compile_options(vj_cpp_direct_code_memory PRIVATE -fsanitize=undefined -fsanitize-trap=undefined)
endif()
if(VJ_DIRECT_SANITIZERS)
    target_compile_options(vj_cpp_direct_code_memory PRIVATE "-fsanitize=${VJ_DIRECT_SANITIZERS}" -fno-omit-frame-pointer)
endif()
