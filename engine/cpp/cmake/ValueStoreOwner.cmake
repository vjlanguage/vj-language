# Shared heap operations are owned once across execution and native compilation.
include("${CMAKE_CURRENT_LIST_DIR}/UnicodeOwner.cmake")

function(vj_add_value_store_owner)
    if(TARGET vj_cpp_value_store)
        return()
    endif()
    get_filename_component(VJ_CPP_VALUE_ROOT "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
    find_package(Threads REQUIRED)
    vj_add_unicode_owner()
    add_library(vj_cpp_value_store STATIC "${VJ_CPP_VALUE_ROOT}/src/value_store.cpp")
    target_include_directories(vj_cpp_value_store PUBLIC
        "${VJ_CPP_VALUE_ROOT}/include" "${VJ_CPP_VALUE_ROOT}/../include")
    target_link_libraries(vj_cpp_value_store PUBLIC Threads::Threads vj_cpp_unicode)
    target_compile_options(vj_cpp_value_store PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(vj_cpp_value_store PROPERTIES
        CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON)
endfunction()
