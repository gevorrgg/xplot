# Third-party dependencies.
#
# Everything is downloaded with FetchContent at configure time and built as
# static libraries, so the project needs nothing pre-installed except a C++23
# compiler and CMake. Archives are pinned by version and SHA-256.
#
# Their licenses are in THIRD-PARTY-LICENSES.txt, which every package contains:
# update it together with a version here.

include(FetchContent)

set(BUILD_SHARED_LIBS OFF)
set(FETCHCONTENT_QUIET ON)

# --- SFML: window, input and 2D rendering ----------------------------------
set(SFML_BUILD_AUDIO   OFF)
set(SFML_BUILD_NETWORK OFF)
# Build FreeType from source and link it statically on every platform (SFML
# would use the system one on Linux), so the app has no FreeType dependency.
set(SFML_USE_SYSTEM_DEPS OFF)
FetchContent_Declare(SFML
    URL      https://github.com/SFML/SFML/archive/refs/tags/3.0.2.tar.gz
    URL_HASH SHA256=0034e05f95509e5d3fb81b1625713e06da7b068f210288ce3fd67106f8f46995
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    # Enable native-resolution (Retina / 4K) rendering on macOS.
    PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/patches/SfmlMacHighDpi.cmake
          COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/patches/SfmlLiveWindowSize.cmake
    SYSTEM
    EXCLUDE_FROM_ALL  # keep their install rules out of our packages
)

# --- Dear ImGui: immediate-mode UI (sources only, no CMake project) --------
FetchContent_Declare(imgui
    URL      https://github.com/ocornut/imgui/archive/refs/tags/v1.91.9.tar.gz
    URL_HASH SHA256=3872a5f90df78fced023c1945f4466b654fd74573370b77b17742149763a7a7c
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    SYSTEM
    EXCLUDE_FROM_ALL  # keep their install rules out of our packages
)

# --- ImGui-SFML: glue between ImGui and SFML -------------------------------
FetchContent_Declare(ImGui-SFML
    URL      https://github.com/SFML/imgui-sfml/archive/refs/tags/v3.0.tar.gz
    URL_HASH SHA256=561a04407dcc913b8f1c25a164ad4907852b51fb4f11907d1ab9db6351af911b
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    SYSTEM
    EXCLUDE_FROM_ALL  # keep their install rules out of our packages
)

# --- muparser: math expression parser --------------------------------------
set(ENABLE_SAMPLES OFF)
set(ENABLE_OPENMP  OFF)
set(BUILD_TESTING  OFF)  # muparser's own self-test; ours are controlled by GC_BUILD_TESTS
FetchContent_Declare(muparser
    URL      https://github.com/beltoforion/muparser/archive/refs/tags/v2.3.5.tar.gz
    URL_HASH SHA256=20b43cc68c655665db83711906f01b20c51909368973116dfc8d7b3c4ddb5dd4
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    SYSTEM
    EXCLUDE_FROM_ALL  # keep their install rules out of our packages
)

FetchContent_MakeAvailable(SFML imgui muparser)

# ImGui-SFML locates ImGui through IMGUI_DIR and reuses the SFML targets above.
set(IMGUI_DIR ${imgui_SOURCE_DIR})
set(IMGUI_SFML_FIND_SFML OFF)
FetchContent_MakeAvailable(ImGui-SFML)

# 32-bit ImWchar lets ImGui render glyphs outside the Basic Multilingual Plane,
# e.g. the Mathematical Italic letters (U+1D400..U+1D7FF) used for formulas.
target_compile_definitions(ImGui-SFML PUBLIC IMGUI_USE_WCHAR32)

# std::string overloads for ImGui::InputText.
target_sources(ImGui-SFML PRIVATE ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp)
target_include_directories(ImGui-SFML SYSTEM PUBLIC $<BUILD_INTERFACE:${imgui_SOURCE_DIR}/misc/cpp>)

# --- GoogleTest: unit tests -------------------------------------------------
if(GC_BUILD_TESTS)
    FetchContent_Declare(googletest
        URL      https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz
        URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
        DOWNLOAD_EXTRACT_TIMESTAMP ON
        SYSTEM
    EXCLUDE_FROM_ALL  # keep their install rules out of our packages
    )
    set(INSTALL_GTEST OFF)
    set(BUILD_GMOCK OFF)
    set(gtest_force_shared_crt ON)  # MSVC: use the same runtime as the project
    FetchContent_MakeAvailable(googletest)
endif()
