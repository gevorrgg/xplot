# `cmake --build build --target docs` generates HTML API documentation from
# the Doxygen comments in src/ into build/docs/html.

find_package(Doxygen QUIET)

if(NOT DOXYGEN_FOUND)
    message(STATUS "Doxygen not found: the 'docs' target is unavailable")
    return()
endif()

set(DOXYGEN_PROJECT_NAME "XPlot")
set(DOXYGEN_PROJECT_BRIEF "${PROJECT_DESCRIPTION}")
set(DOXYGEN_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set(DOXYGEN_USE_MDFILE_AS_MAINPAGE ${PROJECT_SOURCE_DIR}/README.md)
set(DOXYGEN_EXTRACT_ALL YES)
set(DOXYGEN_EXTRACT_PRIVATE NO)
set(DOXYGEN_GENERATE_TREEVIEW YES)
set(DOXYGEN_RECURSIVE YES)
set(DOXYGEN_FILE_PATTERNS *.hpp *.md)
# README.md shows the screenshots; Doxygen copies them into the HTML.
# Formulas are typeset by MathJax in the browser: no LaTeX installation needed.
set(DOXYGEN_USE_MATHJAX YES)
set(DOXYGEN_IMAGE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/screenshots)

doxygen_add_docs(docs
    ${PROJECT_SOURCE_DIR}/README.md
    ${CMAKE_CURRENT_SOURCE_DIR}/ARCHITECTURE.md
    ${PROJECT_SOURCE_DIR}/src
    COMMENT "Generating API documentation with Doxygen"
)
