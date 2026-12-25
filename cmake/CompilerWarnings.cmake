# gc_enable_warnings(<target>)
#
# Enables a strict, portable set of warnings for one of the project's own
# targets. Third-party code fetched in Dependencies.cmake is not affected.
# Also builds the target with the sanitizers of GC_SANITIZE that are not
# applied to everything (see the top-level CMakeLists.txt).
function(gc_enable_warnings target)
    if(GC_SANITIZE AND NOT GC_SANITIZE MATCHES "thread")
        target_compile_options(${target} PRIVATE ${GC_SANITIZE_FLAGS})
    endif()
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        if(GC_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wshadow
            -Wnon-virtual-dtor
            -Woverloaded-virtual
            # GCC's -Wshadow also covers constructor parameters named like
            # members; Clang needs this to report the same, so both agree.
            $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wshadow-field-in-constructor>
        )
        if(GC_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()
