# `cmake --build build --target docs` generates the HTML documentation into
# build/html. The settings are in the Doxyfile at the top of the repository;
# only what depends on this build is added here.

find_package(Doxygen QUIET OPTIONAL_COMPONENTS dot)

if(NOT DOXYGEN_FOUND)
    message(STATUS "Doxygen not found: the 'docs' target is unavailable")
    return()
endif()

if(TARGET Doxygen::dot)
    set(GC_DOCS_HAVE_DOT YES)
else()
    set(GC_DOCS_HAVE_DOT NO)
endif()

# Windows may have no sed; the README is then read as it is, and its pictures
# are missing from the main page.
find_program(GC_SED sed)
mark_as_advanced(GC_SED)
if(GC_SED)
    set(GC_DOCS_FILTER "")
else()
    set(GC_DOCS_FILTER "FILTER_PATTERNS  =")
endif()

# Later settings replace those of the included file.
file(CONFIGURE OUTPUT Doxyfile CONTENT [[
@INCLUDE         = "@PROJECT_SOURCE_DIR@/Doxyfile"
PROJECT_NUMBER   = @PROJECT_VERSION@
OUTPUT_DIRECTORY = "@PROJECT_BINARY_DIR@"
HAVE_DOT         = @GC_DOCS_HAVE_DOT@
@GC_DOCS_FILTER@
]] @ONLY)

# The paths in the Doxyfile are relative to the top of the repository.
add_custom_target(docs
    COMMAND Doxygen::doxygen "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Generating the documentation with Doxygen"
    VERBATIM
)
