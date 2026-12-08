# ---------------------------------------------------------------------------
# gc_concurrency — a thread pool for data-parallel loops. Standard C++ only.
# ---------------------------------------------------------------------------
find_package(Threads REQUIRED)
add_library(gc_concurrency STATIC
    concurrency/ThreadPool.cpp
)
target_include_directories(gc_concurrency PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gc_concurrency PUBLIC Threads::Threads)
gc_enable_warnings(gc_concurrency)

# ---------------------------------------------------------------------------
# gc_math — expression parsing, evaluation and pretty-printing.
# Depends only on muparser; has no knowledge of windows or rendering.
# ---------------------------------------------------------------------------
add_library(gc_math STATIC
    math/Tokenizer.cpp
    math/Expression.cpp
    math/ExpressionPool.cpp
    math/Formatter.cpp
)
target_include_directories(gc_math PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gc_math PRIVATE muparser::muparser)
gc_enable_warnings(gc_math)

# ---------------------------------------------------------------------------
# gc_plot — the plot model (graphs, basis, viewport) and its SFML renderer.
# ---------------------------------------------------------------------------
add_library(gc_plot STATIC
    plot/Mat2.cpp
    plot/Basis.cpp
    plot/AnimatedBasis.cpp
    plot/Graph.cpp
    plot/GraphList.cpp
    plot/Viewport.cpp
    plot/PlotTransform.cpp
    plot/LineClipping.cpp
    plot/GridSpacing.cpp
    plot/CurveSampler.cpp
    plot/Intersections.cpp
    plot/Scene.cpp
    plot/Picking.cpp
    plot/Polyline.cpp
    plot/PlotRenderer.cpp
)
target_include_directories(gc_plot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gc_plot PUBLIC gc_math gc_concurrency SFML::Graphics)
gc_enable_warnings(gc_plot)

# ---------------------------------------------------------------------------
# gc_platform — everything that differs between operating systems, behind
# portable interfaces in platform/*.hpp. Each feature has one source file per
# OS (Feature_macos.mm, Feature_windows.cpp, Feature_linux.cpp), picked here,
# so the rest of the code has no #ifdefs.
# ---------------------------------------------------------------------------
add_library(gc_platform STATIC
    platform/DisplayScale.cpp
    platform/ErrorDialog.cpp
)
target_include_directories(gc_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gc_platform PUBLIC SFML::Window PRIVATE SFML::Graphics)

if(APPLE)
    # Objective-C++ with ARC for the AppKit parts.
    enable_language(OBJCXX)
    set(objc_sources
        platform/DisplayScale_macos.mm
        platform/ErrorDialog_macos.mm
        platform/PinchGesture_macos.mm
    )
    target_sources(gc_platform PRIVATE
        ${objc_sources}
        platform/Appearance_macos.cpp
        platform/ExecutablePath_macos.cpp
        platform/WindowIcon_macos.cpp
    )
    set_source_files_properties(${objc_sources} PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_link_libraries(gc_platform PRIVATE "-framework AppKit")
elseif(WIN32)
    target_sources(gc_platform PRIVATE
        platform/Appearance_default.cpp
        platform/DisplayScale_windows.cpp
        platform/ErrorDialog_windows.cpp
        platform/ExecutablePath_windows.cpp
        platform/PinchGesture_none.cpp
        platform/WindowIcon_default.cpp
    )
else()
    target_sources(gc_platform PRIVATE
        platform/Appearance_default.cpp
        platform/DisplayScale_linux.cpp
        platform/ErrorDialog_linux.cpp
        platform/ExecutablePath_linux.cpp
        platform/PinchGesture_none.cpp
        platform/WindowIcon_default.cpp
    )
endif()
gc_enable_warnings(gc_platform)

# ---------------------------------------------------------------------------
# graphing_calculator — the desktop application: window, event loop and UI.
#
# Built as a native app on each platform:
#   macOS    "Graphing Calculator.app" bundle (icon, Info.plist, assets inside)
#   Windows  GraphingCalculator.exe, GUI subsystem (no console), icon + version
#   Linux    graphing-calculator executable + .desktop entry when installed
# ---------------------------------------------------------------------------
add_executable(graphing_calculator
    main.cpp
    app/Application.cpp
    app/Assets.cpp
    ui/ImGuiSession.cpp
    ui/Fonts.cpp
    ui/Theme.cpp
    ui/Sidebar.cpp
    ui/HoverLabel.cpp
    ui/Cursor.cpp
)
set_target_properties(graphing_calculator PROPERTIES OUTPUT_NAME "${GC_APP_EXECUTABLE}")
target_link_libraries(graphing_calculator PRIVATE gc_plot gc_platform ImGui-SFML::ImGui-SFML)
target_compile_definitions(graphing_calculator PRIVATE
    GC_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
)
gc_enable_warnings(graphing_calculator)

if(APPLE)
    # The .app bundle.
    set(icon ${PROJECT_SOURCE_DIR}/packaging/macos/AppIcon.icns)
    target_sources(graphing_calculator PRIVATE ${icon})
    set_source_files_properties(${icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(graphing_calculator PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST ${PROJECT_SOURCE_DIR}/packaging/macos/Info.plist.in
        MACOSX_BUNDLE_BUNDLE_NAME "${GC_APP_NAME}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${GC_BUNDLE_IDENTIFIER}"
        MACOSX_BUNDLE_ICON_FILE AppIcon
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_COPYRIGHT "Open source"
    )
    set(assets_destination $<TARGET_BUNDLE_CONTENT_DIR:graphing_calculator>/Resources/assets)
else()
    set(assets_destination $<TARGET_FILE_DIR:graphing_calculator>/assets)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # Bundle the C++ runtime so the packaged app also runs on distributions
    # whose system libstdc++ is older than the compiler used to build it.
    # Needs the static libstdc++ (Fedora: package libstdc++-static).
    include(CheckCXXSourceCompiles)
    set(CMAKE_REQUIRED_LINK_OPTIONS -static-libstdc++ -static-libgcc)
    check_cxx_source_compiles(
        "#include <string>\nint main() { return static_cast<int>(std::string(\"x\").size()) - 1; }"
        GC_HAVE_STATIC_LIBSTDCXX)
    unset(CMAKE_REQUIRED_LINK_OPTIONS)
    if(GC_HAVE_STATIC_LIBSTDCXX)
        target_link_options(graphing_calculator PRIVATE -static-libstdc++ -static-libgcc)
    else()
        message(STATUS "Static libstdc++ not found: the app uses the system's libstdc++")
    endif()
endif()

if(WIN32)
    # A GUI application: no console window. SFML::Main provides WinMain().
    set_target_properties(graphing_calculator PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(graphing_calculator PRIVATE SFML::Main)

    set(GC_WINDOWS_ICON ${PROJECT_SOURCE_DIR}/packaging/windows/app.ico)
    configure_file(${PROJECT_SOURCE_DIR}/packaging/windows/app.rc.in
                   ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
    target_sources(graphing_calculator PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/app.rc)
endif()

# Put the assets where the app looks for them first (inside the bundle on
# macOS, next to the executable elsewhere), so the build is runnable as is.
add_custom_command(TARGET graphing_calculator POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/assets "${assets_destination}"
    COMMENT "Copying assets into the application"
)

if(APPLE)
    # Re-sign after the assets were added so the bundle's ad-hoc signature is
    # valid (required to launch on Apple Silicon).
    add_custom_command(TARGET graphing_calculator POST_BUILD
        COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:graphing_calculator>"
        COMMENT "Signing the app bundle (ad hoc)"
    )
endif()

# Lets run.sh find the executable wherever the platform puts it. Only for
# single-configuration generators (Make, Ninja): with Visual Studio each
# configuration has its own executable.
get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT multi_config)
    file(GENERATE OUTPUT ${PROJECT_BINARY_DIR}/app-path.txt
         CONTENT "$<TARGET_FILE:graphing_calculator>")
endif()
