#include "app/Application.hpp"

#include "app/Assets.hpp"
#include "platform/Appearance.hpp"
#include "platform/DisplayScale.hpp"
#include "platform/WindowIcon.hpp"
#include "platform/WindowSizing.hpp"
#include "platform/WindowVisibility.hpp"
#include "plot/Palette.hpp"
#include "plot/Picking.hpp"
#include "plot/view/Zoom.hpp"
#include "ui/Cursor.hpp"
#include "ui/Fonts.hpp"
#include "ui/HoverLabel.hpp"
#include "ui/PointText.hpp"
#include "ui/Theme.hpp"
#include "ui/widgets/Context.hpp"

#include <SFML/Graphics/View.hpp>
#include <SFML/System/Sleep.hpp>
#include <SFML/Window/Mouse.hpp>

#include <imgui-SFML.h>
#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string_view>
#include <utility>

namespace gc {
namespace {

/// True while an ImGui popup (e.g. the color picker) is open; it may overlap
/// the plot and should receive the mouse instead.
bool isImGuiPopupOpen() { return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId); }

/// How close (in logical points) the cursor must be to a curve to pick it.
constexpr float kPickRadius = 10.0f;

/// How close (in logical points) the cursor must be to the tip of î or ĵ.
constexpr float kHandleRadius = 13.0f;

/// Width of the shadow the theme transition's circle casts, in logical points.
constexpr float kTransitionShadow = 28.0f;

/// Window size in logical points.
constexpr sf::Vector2u kInitialSize{1360, 860};
constexpr sf::Vector2u kMinimumSize{760, 480};
constexpr unsigned kAntialiasing = 4;

/// Longest sleeps between looking for events, in seconds: short enough for
/// input to feel immediate, and longer while the window cannot be seen.
constexpr double kEventPollSeconds = 0.008;
constexpr double kHiddenPollSeconds = 0.05;

/// How often a still window checks the system's theme, the title bar and the
/// display's scale, in seconds.
constexpr double surroundings_check_seconds = 0.25;

/// Seconds on a clock that never jumps.
double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

sf::RenderWindow createWindow() {
    constexpr std::string_view kTitle = "XPlot";

    sf::ContextSettings settings;
    settings.antiAliasingLevel = kAntialiasing;

    sf::RenderWindow window(sf::VideoMode(kInitialSize),
                            sf::String::fromUtf8(kTitle.begin(), kTitle.end()), sf::Style::Default,
                            sf::State::Windowed, settings);
    return window;
}

/// Cmd+B on macOS (Ctrl+B elsewhere): show or hide the sidebar. The
/// physical key counts, so it works in any layout (in a Russian one, B
/// types "и").
bool isSidebarShortcut(const sf::Event::KeyPressed& key) {
    const bool is_key_b =
        key.scancode == sf::Keyboard::Scancode::B || key.code == sf::Keyboard::Key::B;
    return is_key_b && (key.system || key.control);
}

}  // namespace

Application::Application()
    : m_assets(findAssetsDirectory()),
      m_window(createWindow()),
      m_pixelScale(platform::displayScale(m_window)),
      m_imgui(m_window),
      m_pinch_source(m_window),
      m_sidebar(platform::prefersFloatingSidebar() ? ui::Sidebar::Placement::Floating
                                                   : ui::Sidebar::Placement::Docked,
                std::string(platform::shortcutModifierName()) + "+B"),
      m_themeSwitch(platform::prefersFloatingSidebar() ? ui::Sidebar::kIslandMargin : 8.0f),
      m_renderer(m_assets / "fonts" / "Inter-Regular.ttf"),
      m_liveResize(m_window, [this] { renderWhileResizing(); }) {
    applyPixelScale();  // before anything is laid out
    platform::openAtSize(m_window, kInitialSize, kMinimumSize, m_pixelScale);
    platform::setWindowIcon(m_window, m_assets / "icons" / "icon-256.png");

    // Draw under the title bar, so it changes with the theme like the rest.
    platform::extendIntoTitleBar(m_window);
    updateTitleBar();
    onResize(m_window.getSize());  // the content now reaches the top of the window

    m_graphs.add();  // an empty field to type the first function in
}

int Application::run() {
    m_scheduler.wake(now());
    renderFrame();  // whatever the system says yet, so the window does not open empty
    bool wasVisible = true;
    while (true) {
        processEvents();
        if (!m_window.isOpen()) return 0;
        setVerticalSync(true);  // off while the window was being resized

        const bool is_visible = platform::isWindowVisible(m_window);
        if (is_visible && (!wasVisible || have_surroundings_changed())) m_scheduler.wake(now());
        wasVisible = is_visible;
        if (!is_visible) {
            m_scheduler.pause();
            sf::sleep(sf::seconds(static_cast<float>(kHiddenPollSeconds)));
            continue;
        }

        const double time = now();
        const double seconds_to_wait = m_scheduler.untilNextFrame(time, choose_pace(time));
        if (seconds_to_wait <= 0.0) {
            renderFrame();
        } else {
            sf::sleep(
                sf::seconds(static_cast<float>(std::min(seconds_to_wait, kEventPollSeconds))));
        }
    }
}

FrameScheduler::Pace Application::choose_pace(double time) const {
    // A button held down repeats (zoom), though the mouse does not move.
    const bool is_focused = m_window.hasFocus();
    const bool is_holding =
        is_focused && ImGui::IsAnyItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    const bool is_animating = m_viewport.isAnimating() || m_basis.isAnimating() ||
                              m_parameters.isAnimating() || m_sidebar.isAnimating() ||
                              m_themeSwitch.isAnimating() || m_themeTransition.isRunning();
    const bool is_blinking = is_focused && ImGui::GetIO().WantTextInput;
    return m_scheduler.choose_pace(time, is_animating || is_holding, is_blinking);
}

bool Application::have_surroundings_changed() {
    if (m_window.getSize() != m_drawnSize) return true;
    const double time = now();
    if (time < m_next_surroundings_check) return false;
    m_next_surroundings_check = time + surroundings_check_seconds;
    const bool has_scale_changed = followDisplayScale();
    return has_scale_changed || platform::systemPrefersDark() != m_is_system_dark ||
           platform::measure_title_bar(m_window) != m_titleBar;
}

void Application::applyPixelScale() {
    ui::applyTheme(m_pixelScale);
    ui::setContext({.fonts = ui::loadFonts(m_assets / "fonts", m_pixelScale), .pixelScale = m_pixelScale});
    m_renderer.setPixelScale(m_pixelScale);
    m_viewport.setPixelScale(m_pixelScale);
}

bool Application::followDisplayScale() {
    const float new_scale = platform::displayScale(m_window);
    if (new_scale == m_pixelScale) return false;
    const float old_scale = std::exchange(m_pixelScale, new_scale);
    m_drag.end();  // its positions are in the old pixels
    applyPixelScale();
    platform::adaptToScale(m_window, kMinimumSize, old_scale, new_scale);
    updateTitleBar();
    onResize(m_window.getSize());
    return true;
}

void Application::processEvents() {
    while (const std::optional event = m_window.pollEvent()) {
        ImGui::SFML::ProcessEvent(m_window, *event);
        m_scheduler.wake(now());

        if (event->is<sf::Event::Closed>()) {
            m_window.close();
            return;
        } else if (event->is<sf::Event::FocusLost>()) {
            // The button may be released where the window does not hear of
            // it: the plot would stick to the mouse.
            m_drag.end();
        } else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
            onResize(resized->size);
        } else {
            handlePlotInput(*event);
        }
    }

    // Pinch gestures are gathered natively while the events above are polled.
    for (const platform::Pinch& pinch : m_pinch_source.takePending()) {
        m_scheduler.wake(now());
        handlePinch(pinch);
    }
}

void Application::handlePinch(const platform::Pinch& pinch) {
    if (!isOnPlot(pinch.position)) return;

    // Applied immediately, not animated, so the plot follows the fingers.
    if (pinch.fingers) {
        // Each axis zooms by how far the fingers spread along it: sideways
        // zooms X, up and down zooms Y, diagonally both.
        const plot::Vec2d factors = plot::zoom::compute_pinch_factors(
            plot::Vec2d(pinch.fingers->before), plot::Vec2d(pinch.fingers->after));
        m_viewport.zoomImmediately(pinch.position, factors);
    } else {
        // Direction unknown: uniform. log(1 + m) because the fingers' spread
        // changed by the factor 1 + m, and the scale follows it exactly.
        const double exponent = std::log1p(pinch.magnification) * plot::zoom::kPinchGain;
        m_viewport.zoomImmediately(pinch.position, plot::zoom::compute_factor(exponent));
    }
}

void Application::handlePlotInput(const sf::Event& event) {
    if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>()) {
        handleMousePress(*press);
    } else if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>()) {
        if (release->button == sf::Mouse::Button::Left) m_drag.end();
    } else if (const auto* move = event.getIf<sf::Event::MouseMoved>()) {
        // Shift turns the snapping off. (ImGui tracks the modifiers from key
        // events; polling the keyboard would need extra permissions on macOS.)
        m_drag.moveTo(sf::Vector2f(move->position), !ImGui::GetIO().KeyShift);
    } else if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        handleMouseWheel(*wheel);
    } else if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        handleKeyPress(*key);
    }
}

bool Application::isOnWindowDragStrip(sf::Vector2f position) const {
    // The strip the app draws under the title bar still moves the window,
    // where nothing clickable is.
    return position.y < m_titleBar.height && !ImGui::IsAnyItemHovered() && !isImGuiPopupOpen();
}

void Application::handleMousePress(const sf::Event::MouseButtonPressed& press) {
    const sf::Vector2f position(press.position);
    if (press.button == sf::Mouse::Button::Left && isOnWindowDragStrip(position)) {
        platform::dragWindow(m_window);
        // The drag swallows the release: tell ImGui the button is up.
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        return;
    }
    if (press.button == sf::Mouse::Button::Left && isOnPlot(position)) {
        m_drag.begin(position, basisHandleAt(position));
    }
}

void Application::handleMouseWheel(const sf::Event::MouseWheelScrolled& wheel) {
    const sf::Vector2f position(wheel.position);
    if (wheel.wheel == sf::Mouse::Wheel::Vertical && isOnPlot(position)) {
        m_viewport.zoom(position, plot::zoom::compute_factor(wheel.delta *
                                                             plot::zoom::exponent_per_wheel_notch));
    }
}

void Application::handleKeyPress(const sf::Event::KeyPressed& key) {
    // Even while typing: no text field uses the shortcut.
    if (isSidebarShortcut(key)) {
        m_sidebar.toggle();
        return;
    }
    if (ImGui::GetIO().WantCaptureKeyboard) return;  // typing in a text field
    const sf::Vector2f center = m_viewport.focusCenter();
    switch (key.code) {
        case sf::Keyboard::Key::Home: m_viewport.reset(); break;
        case sf::Keyboard::Key::Equal:
        case sf::Keyboard::Key::Add:
            m_viewport.zoom(center, plot::zoom::compute_factor(plot::zoom::exponent_per_step));
            break;
        case sf::Keyboard::Key::Hyphen:
        case sf::Keyboard::Key::Subtract:
            m_viewport.zoom(center, plot::zoom::compute_factor(-plot::zoom::exponent_per_step));
            break;
        default: break;
    }
}

std::optional<plot::BasisVector> Application::basisHandleAt(sf::Vector2f mouse) const {
    if (!m_showBasisVectors) return std::nullopt;
    return plot::findBasisHandleNear(transform(), mouse, kHandleRadius * m_pixelScale);
}

void Application::onResize(sf::Vector2u size) {
    m_drawnSize = size;
    m_window.setView(sf::View(sf::FloatRect({0.0f, 0.0f}, sf::Vector2f(size))));
    m_themeTransition.cancel();  // its picture has the old size
    // A window resized, or gone to or back from full screen, keeps the plot
    // centred where it was centred; only the sidebar sliding keeps it still.
    updateCanvas(plot::Viewport::Keep::Centre);
}

void Application::updateCanvas(plot::Viewport::Keep keep) {
    const sf::Vector2f window_size(m_window.getSize());
    // The focus — what the panel leaves uncovered — is right of it. A
    // docked panel takes its strip from the plot; under a floating one the
    // plot goes on, so the canvas is the whole window.
    const float sidebar_width =
        std::min(m_sidebar.reservedWidth(window_size.x), window_size.x - 1.0f);
    const sf::FloatRect focus{{sidebar_width, 0.0f},
                              {std::max(1.0f, window_size.x - sidebar_width), window_size.y}};
    if (m_sidebar.placement() == ui::Sidebar::Placement::Floating) {
        m_viewport.setCanvas({{0.0f, 0.0f}, window_size}, focus, keep);
    } else {
        m_viewport.setCanvas(focus, keep);
    }
}

bool Application::isOnPlot(sf::Vector2f position) const {
    // Decided by the position itself. ImGui's WantCaptureMouse is not used:
    // ImGui-SFML only learns the cursor position from mouse-move events
    // received while the window has focus, so until then it believes the
    // cursor is at (0, 0) — over the sidebar — and claims every event.
    const sf::Vector2f window_size(m_window.getSize());
    return m_viewport.contains(position) && !m_sidebar.covers(position, window_size) &&
           !m_themeSwitch.covers(position, window_size) && !isImGuiPopupOpen();
}

void Application::updateTitleBar() {
    // Asked every frame: the window buttons may move as the window enters or
    // leaves full screen, and the sidebar and the corner buttons follow them.
    m_titleBar = platform::measure_title_bar(m_window);
    const bool has_window_buttons = m_titleBar.windowButtons.size.x > 0.0f;
    m_sidebar.setWindowButtons(has_window_buttons ? std::optional(m_titleBar.windowButtons)
                                                  : std::nullopt);
    m_themeSwitch.setRow(has_window_buttons ? std::optional(m_titleBar.windowButtons.getCenter().y)
                                            : std::nullopt);
}

void Application::updateTheme() {
    m_is_system_dark = platform::systemPrefersDark();
    m_themeSwitch.followSystem(m_is_system_dark);
    const bool is_dark = m_themeSwitch.isDark();
    if (m_is_dark == is_dark) {
        m_is_capture_pending = false;  // switched back before it changed
        return;
    }
    if (m_is_dark && !m_themeTransition.isReady() && !m_has_capture_failed) {
        m_is_capture_pending = true;  // first this frame, in the old theme, is captured
        return;
    }
    m_is_dark = is_dark;
    m_has_capture_failed = false;
    ui::setDarkTheme(is_dark);
    m_renderer.setTheme(plot::canvasTheme(is_dark));
    platform::setDarkTitleBar(m_window, is_dark);
    const sf::Vector2f window_size(m_window.getSize());
    // Dark spreads out from the button; light pulls the dark back into it.
    m_themeTransition.start(
        m_themeSwitch.center(window_size), window_size,
        is_dark ? ThemeTransition::Direction::Outward : ThemeTransition::Direction::Inward,
        kTransitionShadow * m_pixelScale);
}

void Application::renderWhileResizing() noexcept {
    if (m_is_busy || !m_window.isOpen()) return;
    // The window's edge waits for this frame: waiting for the screen's refresh
    // too would make it lag behind a fast mouse.
    setVerticalSync(false);
    m_scheduler.wake(now());
    renderFrame();
}

void Application::setVerticalSync(bool enabled) {
    if (m_is_vertical_sync_on == enabled) return;
    m_is_vertical_sync_on = enabled;
    m_window.setVerticalSyncEnabled(enabled);
}

void Application::renderFrame() {
    m_is_busy = true;
    const sf::Time elapsed = advanceFrameClock();
    updateAppearance();  // before any widget, so the whole frame has one theme
    ImGui::SFML::Update(m_window, elapsed);  // starts the interface's frame
    advanceAnimations(elapsed);
    const CursorTargets targets = findCursorTargets();
    drawInterface(targets, elapsed);
    drawPlot(targets, elapsed);
    m_window.display();
    m_is_busy = false;
}

sf::Time Application::advanceFrameClock() {
    const double time = now();
    if (m_scheduler.beginFrame(time, choose_pace(time))) m_frameTimer.resume();
    return sf::seconds(static_cast<float>(m_frameTimer.smooth(m_frameClock.restart().asSeconds())));
}

void Application::updateAppearance() {
    updateTheme();
    updateTitleBar();
    // Entering or leaving full screen, or the title bar changing, may resize
    // the drawing area without a resize event.
    if (m_window.getSize() != m_drawnSize) onResize(m_window.getSize());
}

void Application::advanceAnimations(sf::Time elapsed) {
    m_viewport.update(elapsed.asSeconds());
    m_basis.update(elapsed.asSeconds());
    m_parameters.animate(elapsed.asSeconds());
    m_parameters.sync_with_graphs(m_graphs);
    if (!m_showBasisVectors && m_drag.vector()) m_drag.end();
}

Application::CursorTargets Application::findCursorTargets() {
    // What is under the mouse: a point of the plane in basis coordinates
    // and, maybe, a basis vector's tip or a curve point.
    CursorTargets targets{.transform = transform(), .activeHandle = m_drag.vector()};
    const sf::Vector2f mouse(sf::Mouse::getPosition(m_window));
    const bool is_mouse_on_plot = m_window.hasFocus() && isOnPlot(mouse);

    // Curves and intersections for this view; cached, so a still frame
    // costs nothing.
    m_scene.update(m_graphs, targets.transform);

    if (is_mouse_on_plot) {
        targets.cursor = ui::describePoint(targets.transform.toCoordinates(mouse),
                                           targets.transform.unitsPerPixel());
        if (!m_drag.isPanning() && !targets.activeHandle) targets.activeHandle = basisHandleAt(mouse);
        if (!m_drag.isPanning() && !targets.activeHandle) {
            targets.highlight = plot::findPointNear(m_graphs, m_scene, targets.transform, mouse,
                                                    kPickRadius * m_pixelScale);
        }
    }
    return targets;
}

void Application::drawInterface(const CursorTargets& targets, sf::Time elapsed) {
    // The pointing hand over what reacts to the mouse: the tips of î and ĵ,
    // and intersection markers, whose coordinates appear on hover.
    const bool is_over_marker =
        targets.highlight && targets.highlight->kind == plot::CurvePoint::Kind::Intersection;
    if (targets.activeHandle || is_over_marker) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    m_sidebar.draw({.graphs = m_graphs,
                    .parameters = m_parameters,
                    .viewport = m_viewport,
                    .basis = m_basis,
                    .showBasisVectors = m_showBasisVectors,
                    .cursor = targets.cursor,
                    .scene = &m_scene});
    m_themeSwitch.draw(elapsed.asSeconds(), sf::Vector2f(m_window.getSize()));
    m_parameters.sync_with_graphs(m_graphs);  // a formula or a slider may have changed
    updateCanvas();  // the sidebar may be sliding in or out
    ui::usePointerOverClickableItems();
    if (targets.highlight) {
        ui::drawHoverLabel(
            *targets.highlight,
            ui::describePoint(targets.highlight->coordinates, targets.transform.unitsPerPixel()));
    }
}

void Application::drawPlot(const CursorTargets& targets, sf::Time elapsed) {
    m_window.clear(plot::canvasTheme(m_is_dark.value_or(false)).background);
    // The sidebar may have changed the basis, a formula or a parameter: draw
    // the latest.
    const plot::PlotTransform latest_transform = transform();
    m_scene.update(m_graphs, latest_transform);
    m_renderer.draw(
        m_window, latest_transform, m_graphs, m_scene, targets.highlight,
        {.are_vectors_visible = m_showBasisVectors, .active_vector = targets.activeHandle});
    ImGui::SFML::Render(m_window);  // the interface on top of the plot
    m_themeTransition.draw(m_window, elapsed.asSeconds());
    if (m_is_capture_pending) {
        m_is_capture_pending = false;
        m_has_capture_failed = !m_themeTransition.capture(m_window);
    }
}

}  // namespace gc
