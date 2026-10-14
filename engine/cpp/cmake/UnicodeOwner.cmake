# Unicode transformations are owned once across typed and existing host paths.
function(vj_add_unicode_owner)
    if(TARGET vj_cpp_unicode)
        return()
    endif()
    get_filename_component(VJ_CPP_UNICODE_ROOT "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
    add_library(vj_cpp_unicode STATIC "${VJ_CPP_UNICODE_ROOT}/src/string_unicode.cpp"
        "${VJ_CPP_UNICODE_ROOT}/../../src/vendor/utf8proc/utf8proc.c")
    target_include_directories(vj_cpp_unicode PUBLIC "${VJ_CPP_UNICODE_ROOT}/include")
    set_source_files_properties("${VJ_CPP_UNICODE_ROOT}/../../src/vendor/utf8proc/utf8proc.c"
        PROPERTIES COMPILE_DEFINITIONS UTF8PROC_STATIC)
    target_compile_options(vj_cpp_unicode PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(vj_cpp_unicode PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON)
endfunction()
