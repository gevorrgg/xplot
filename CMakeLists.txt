cmake_minimum_required(VERSION 3.28)

# macOS: the oldest system the app runs on. 13.3 is the first whose C++
# library provides std::format for floating-point numbers.
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.3" CACHE STRING "Minimum macOS version" FORCE)
endif()

project(XPlot
    VERSION 2.3.4
    DESCRIPTION "Interactive function plotter built on SFML, Dear ImGui and muparser"
    LANGUAGES CXX
)

# ---------------------------------------------------------------------------
# Global settings
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(GC_BUILD_TESTS "Build unit tests" ${PROJECT_IS_TOP_LEVEL})
option(GC_BUILD_DOCS "Add a 'docs' target that runs Doxygen (if installed)" ON)
option(GC_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
set(GC_SANITIZE "" CACHE STRING
    "Build everything with these sanitizers (GCC/Clang), e.g. 'thread' or 'address,undefined'")

# Names of the application on each platform.
set(GC_APP_NAME "XPlot")
set(GC_BUNDLE_IDENTIFIER "org.xplot.app")
if(APPLE)
    set(GC_APP_EXECUTABLE "${GC_APP_NAME}")  # → "XPlot.app"
elseif(WIN32)
    set(GC_APP_EXECUTABLE "XPlot")             # → XPlot.exe
else()
    set(GC_APP_EXECUTABLE "xplot")             # → /usr/bin/xplot
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Sanitizers apply to the libraries too: ThreadSanitizer needs every memory
# access instrumented, or it reports races that are not there.
if(GC_SANITIZE)
    if(MSVC)
        message(FATAL_ERROR "GC_SANITIZE is for GCC and Clang")
    endif()
    add_compile_options(-fsanitize=${GC_SANITIZE} -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=${GC_SANITIZE})
endif()

include(CompilerWarnings)
include(Dependencies)

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------
add_subdirectory(src)

include(Packaging)

if(GC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(GC_BUILD_DOCS)
    add_subdirectory(docs)
endif()
