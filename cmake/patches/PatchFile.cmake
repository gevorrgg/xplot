# Shared by the patches FetchContent applies to the libraries' sources.

# gc_patch_file(<file> <original> <patched>)
#
# Replaces the text <original> by <patched> in <file>. Does nothing if that is
# already done, as CMake may run a patch again, and fails if neither text is
# there: the library was updated and the patch must be too.
function(gc_patch_file file original patched)
    file(READ "${file}" content)
    string(FIND "${content}" "${patched}" already_patched)
    if(already_patched GREATER -1)
        return()
    endif()

    string(FIND "${content}" "${original}" position)
    if(position EQUAL -1)
        get_filename_component(patch "${CMAKE_SCRIPT_MODE_FILE}" NAME)
        message(FATAL_ERROR "${patch}: pattern not found in ${file}; update the patch for this version of the library.")
    endif()

    string(REPLACE "${original}" "${patched}" content "${content}")
    file(WRITE "${file}" "${content}")
endfunction()
