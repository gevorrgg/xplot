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
    math/NumberFormat.cpp
)
target_include_directories(gc_math PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gc_math PRIVATE muparser::muparser)
gc_enable_warnings(gc_math)

# ---------------------------------------------------------------------------
# gc_plot — the plot model (graphs, basis, viewport) and its SFML renderer.
# ---------------------------------------------------------------------------
add_library(gc_plot STATIC
    plot/geometry/Mat2.cpp
    plot/Palette.cpp
    plot/view/Basis.cpp
    plot/view/AnimatedBasis.cpp
    plot/graphs/Graph.cpp
    plot/graphs/Parameters.cpp
    plot/graphs/GraphList.cpp
    plot/view/Viewport.cpp
    plot/view/PlotDrag.cpp
    plot/view/PlotTransform.cpp
    plot/geometry/LineClipping.cpp
    plot/rendering/GridSpacing.cpp
    plot/curves/CurveSampler.cpp
    plot/curves/ImplicitCurve.cpp
    plot/curves/FunctionIntersections.cpp
    plot/curves/CurveIntersections.cpp
    plot/Scene.cpp
    plot/Picking.cpp
    plot/geometry/Polyline.cpp
    plot/rendering/PlotRenderer.cpp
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
    platform/WindowSizing.cpp
)
target_include_directories(gc_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gc_platform PUBLIC SFML::Window PRIVATE SFML::Graphics)

if(APPLE)
    # Objective-C++ with ARC for the AppKit parts.
    enable_language(OBJCXX)
    set(objc_sources
        platform/Appearance_macos.mm
        platform/DisplayScale_macos.mm
        platform/ErrorDialog_macos.mm
        platform/LiveResize_macos.mm
        platform/PinchGesture_macos.mm
        platform/WindowSizing_macos.mm
        platform/WindowVisibility_macos.mm
    )
    target_sources(gc_platform PRIVATE
        ${objc_sources}
        platform/ExecutablePath_macos.cpp
        platform/WindowIcon_macos.cpp
    )
    set_source_files_properties(${objc_sources} PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    target_link_libraries(gc_platform PRIVATE "-framework AppKit")
elseif(WIN32)
    target_sources(gc_platform PRIVATE
        platform/Appearance_windows.cpp
        platform/DisplayScale_windows.cpp
        platform/ErrorDialog_windows.cpp
        platform/ExecutablePath_windows.cpp
        platform/LiveResize_windows.cpp
        platform/PinchGesture_none.cpp
        platform/WindowIcon_default.cpp
        platform/WindowSizing_windows.cpp
        platform/WindowVisibility_windows.cpp
    )
    target_link_libraries(gc_platform PRIVATE comctl32 dwmapi)
else()
    target_sources(gc_platform PRIVATE
        platform/Appearance_linux.cpp
        platform/DisplayScale_linux.cpp
        platform/ErrorDialog_linux.cpp
        platform/ExecutablePath_linux.cpp
        platform/LiveResize_none.cpp
        platform/PinchGesture_none.cpp
        platform/WindowIcon_default.cpp
        platform/WindowSizing_linux.cpp
        platform/WindowVisibility_linux.cpp
    )
    target_link_libraries(gc_platform PRIVATE Threads::Threads)
endif()
gc_enable_warnings(gc_platform)

# ---------------------------------------------------------------------------
# gc_ui — the Dear ImGui interface.
#   widgets/  building blocks: Style, Text, Button, TextInput, Card, Island…
#   sidebar/  the sidebar's sections, built from those widgets
# ---------------------------------------------------------------------------
add_library(gc_ui STATIC
    ui/AngleFormat.cpp
    ui/Cursor.cpp
    ui/Fonts.cpp
    ui/HoverLabel.cpp
    ui/ImGuiSession.cpp
    ui/Sidebar.cpp
    ui/Theme.cpp
    ui/ThemeSwitch.cpp
    ui/sidebar/BasisEditor.cpp
    ui/sidebar/Examples.cpp
    ui/sidebar/Footer.cpp
    ui/sidebar/FunctionList.cpp
    ui/sidebar/ParameterList.cpp
    ui/sidebar/SyntaxHelp.cpp
    ui/widgets/Containers.cpp
    ui/widgets/Context.cpp
    ui/widgets/Icons.cpp
    ui/widgets/Style.cpp
    ui/widgets/Widgets.cpp
)
target_include_directories(gc_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gc_ui PUBLIC gc_plot gc_math ImGui-SFML::ImGui-SFML)
gc_enable_warnings(gc_ui)

# ---------------------------------------------------------------------------
# xplot — the desktop application: window, event loop and UI.
#
# Built as a native app on each platform:
#   macOS    "XPlot.app" bundle (icon, Info.plist, assets inside)
#   Windows  XPlot.exe, GUI subsystem (no console), icon + version
#   Linux    xplot executable + .desktop entry when installed
# ---------------------------------------------------------------------------
add_executable(xplot
    main.cpp
    app/Application.cpp
    app/Assets.cpp
    app/ThemeTransition.cpp
)
set_target_properties(xplot PROPERTIES OUTPUT_NAME "${GC_APP_EXECUTABLE}")
target_link_libraries(xplot PRIVATE gc_ui gc_plot gc_platform ImGui-SFML::ImGui-SFML)
target_compile_definitions(xplot PRIVATE
    GC_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
)
gc_enable_warnings(xplot)

if(APPLE)
    # The .app bundle.
    # Assets.car holds the icon with its dark and tinted appearances (macOS 26 and
    # newer); AppIcon.icns is the plain fallback.
    set(icons
        ${PROJECT_SOURCE_DIR}/packaging/macos/AppIcon.icns
        ${PROJECT_SOURCE_DIR}/packaging/macos/Assets.car
    )
    set(resources ${icons} ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/THIRD-PARTY-LICENSES.txt)
    target_sources(xplot PRIVATE ${resources})
    set_source_files_properties(${resources} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(xplot PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST ${PROJECT_SOURCE_DIR}/packaging/macos/Info.plist.in
        MACOSX_BUNDLE_BUNDLE_NAME "${GC_APP_NAME}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${GC_BUNDLE_IDENTIFIER}"
        MACOSX_BUNDLE_ICON_FILE AppIcon
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_COPYRIGHT "© 2026 Gevorg Khachatryan. MIT License."
    )
    set(assets_destination $<TARGET_BUNDLE_CONTENT_DIR:xplot>/Resources/assets)
else()
    set(assets_destination $<TARGET_FILE_DIR:xplot>/assets)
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
        target_link_options(xplot PRIVATE -static-libstdc++ -static-libgcc)
    else()
        message(STATUS "Static libstdc++ not found: the app uses the system's libstdc++")
    endif()
endif()

if(WIN32)
    # A GUI application: no console window. SFML::Main provides WinMain().
    set_target_properties(xplot PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(xplot PRIVATE SFML::Main)

    set(GC_WINDOWS_ICON ${PROJECT_SOURCE_DIR}/packaging/windows/app.ico)
    configure_file(${PROJECT_SOURCE_DIR}/packaging/windows/app.rc.in
                   ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
    target_sources(xplot PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/app.rc)
endif()

# Put the assets where the app looks for them first (inside the bundle on
# macOS, next to the executable elsewhere), so the build is runnable as is.
add_custom_command(TARGET xplot POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/assets "${assets_destination}"
    COMMENT "Copying assets into the application"
)

if(APPLE)
    # Re-sign after the assets were added so the bundle's ad-hoc signature is
    # valid (required to launch on Apple Silicon).
    add_custom_command(TARGET xplot POST_BUILD
        COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:xplot>"
        COMMENT "Signing the app bundle (ad hoc)"
    )
endif()

# Lets scripts/run.sh find the executable wherever the platform puts it. Only for
# single-configuration generators (Make, Ninja): with Visual Studio each
# configuration has its own executable.
get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT multi_config)
    file(GENERATE OUTPUT ${PROJECT_BINARY_DIR}/app-path.txt
         CONTENT "$<TARGET_FILE:xplot>")
endif()
