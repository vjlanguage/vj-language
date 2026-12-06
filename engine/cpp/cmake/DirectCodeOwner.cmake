# One executable-memory owner recipe for the maintained component product.
function(vj_add_code_memory_owner)
    if(TARGET vj_cpp_direct_code_memory)
        return()
    endif()
    get_filename_component(VJ_CPP_DIRECT_ROOT "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
    include("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ValueStoreOwner.cmake")
    vj_add_value_store_owner()
    set(ASMJIT_STATIC ON CACHE BOOL "Link the pinned assembler statically" FORCE)
    set(ASMJIT_TEST OFF CACHE BOOL "Upstream assembler development tests" FORCE)
    set(ASMJIT_NO_BUILDER ON CACHE BOOL "Direct assembler only" FORCE)
    set(ASMJIT_NO_COMPILER ON CACHE BOOL "No assembler register allocator" FORCE)
    set(ASMJIT_NO_UJIT ON CACHE BOOL "No experimental universal compiler" FORCE)
    add_subdirectory("${VJ_CPP_DIRECT_ROOT}/../../third_party/vendor/asmjit" ${CMAKE_CURRENT_BINARY_DIR}/asmjit EXCLUDE_FROM_ALL)
    add_library(vj_cpp_direct_code_memory STATIC
        "${VJ_CPP_DIRECT_ROOT}/src/direct_code_memory.cpp"
        "${VJ_CPP_DIRECT_ROOT}/src/glibc_compat.cpp"
    )
    target_include_directories(vj_cpp_direct_code_memory PUBLIC "${VJ_CPP_DIRECT_ROOT}/src" "${VJ_CPP_DIRECT_ROOT}/include" "${VJ_CPP_DIRECT_ROOT}/../include" "${VJ_CPP_DIRECT_ROOT}/../../include")
    target_link_libraries(vj_cpp_direct_code_memory PUBLIC asmjit::asmjit vj_cpp_value_store ${CMAKE_DL_LIBS})
    target_compile_options(vj_cpp_direct_code_memory PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(vj_cpp_direct_code_memory PROPERTIES
        CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON)
    if((CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64") OR
       (APPLE AND CMAKE_OSX_ARCHITECTURES MATCHES "arm64"))
        find_package(Threads REQUIRED)
        set(VJ_DIRECT_DOCTEST_ROOT "${VJ_CPP_DIRECT_ROOT}/../../tests/doctest/engine")
        add_executable(vj_cpp_direct_code_memory_test EXCLUDE_FROM_ALL
            "${VJ_DIRECT_DOCTEST_ROOT}/direct_code_memory_test.cpp"
            "${VJ_DIRECT_DOCTEST_ROOT}/isolated_doctest.cpp")
        target_include_directories(vj_cpp_direct_code_memory_test PRIVATE "${VJ_CPP_DIRECT_ROOT}/tests")
        target_include_directories(vj_cpp_direct_code_memory_test SYSTEM PRIVATE
            "${VJ_CPP_DIRECT_ROOT}/../../third_party/vendor/doctest")
        target_link_libraries(vj_cpp_direct_code_memory_test PRIVATE vj_cpp_direct_code_memory Threads::Threads)
        target_compile_options(vj_cpp_direct_code_memory_test PRIVATE
            -UNDEBUG -fasynchronous-unwind-tables -fno-omit-frame-pointer -fno-optimize-sibling-calls)
    endif()
endfunction()

function(vj_add_component_code_owner)
    if(TARGET vj_cpp_component_code)
        return()
    endif()
    vj_add_code_memory_owner()
    get_filename_component(VJ_CPP_DIRECT_ROOT "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
    add_library(vj_cpp_component_code STATIC "${VJ_COMPONENT_BASELINE_SOURCE}")
    target_link_libraries(vj_cpp_component_code PUBLIC vj_cpp_direct_code_memory)
    target_compile_options(vj_cpp_component_code PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(vj_cpp_component_code PROPERTIES
        CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON)
endfunction()
