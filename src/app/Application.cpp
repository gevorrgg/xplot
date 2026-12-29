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
constexpr double kLookSeconds = 0.25;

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
    const bool keyB = key.scancode == sf::Keyboard::Scancode::B || key.code == sf::Keyboard::Key::B;
    return keyB && (key.system || key.control);
}

}  // namespace

Application::Application()
    : m_assets(findAssetsDirectory()),
      m_window(createWindow()),
      m_pixelScale(platform::displayScale(m_window)),
      m_imgui(m_window),
      m_pinch(m_window),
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

        const bool visible = platform::isWindowVisible(m_window);
        if (visible && (!wasVisible || surroundingsChanged())) m_scheduler.wake(now());
        wasVisible = visible;
        if (!visible) {
            m_scheduler.pause();
            sf::sleep(sf::seconds(static_cast<float>(kHiddenPollSeconds)));
            continue;
        }

        const double time = now();
        const double wait = m_scheduler.untilNextFrame(time, pace(time));
        if (wait <= 0.0) {
            renderFrame();
        } else {
            sf::sleep(sf::seconds(static_cast<float>(std::min(wait, kEventPollSeconds))));
        }
    }
}

FrameScheduler::Pace Application::pace(double time) const {
    // A button held down repeats (zoom), though the mouse does not move.
    const bool focused = m_window.hasFocus();
    const bool holding = focused && ImGui::IsAnyItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    const bool animating = m_viewport.isAnimating() || m_basis.isAnimating() || m_parameters.isAnimating() ||
                           m_sidebar.isAnimating() || m_themeSwitch.isAnimating() || m_themeTransition.isRunning();
    const bool blinking = focused && ImGui::GetIO().WantTextInput;
    return m_scheduler.pace(time, animating || holding, blinking);
}

bool Application::surroundingsChanged() {
    if (m_window.getSize() != m_drawnSize) return true;
    const double time = now();
    if (time < m_nextLook) return false;
    m_nextLook = time + kLookSeconds;
    const bool scaled = followDisplayScale();
    return scaled || platform::systemPrefersDark() != m_systemDark ||
           platform::measure_title_bar(m_window) != m_titleBar;
}

void Application::applyPixelScale() {
    ui::applyTheme(m_pixelScale);
    ui::setContext({.fonts = ui::loadFonts(m_assets / "fonts", m_pixelScale), .pixelScale = m_pixelScale});
    m_renderer.setPixelScale(m_pixelScale);
    m_viewport.setPixelScale(m_pixelScale);
}

bool Application::followDisplayScale() {
    const float scale = platform::displayScale(m_window);
    if (scale == m_pixelScale) return false;
    const float previous = std::exchange(m_pixelScale, scale);
    m_drag.end();  // its positions are in the old pixels
    applyPixelScale();
    platform::adaptToScale(m_window, kMinimumSize, previous, scale);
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
    for (const platform::Pinch& pinch : m_pinch.takePending()) {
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
    const sf::Vector2f window(m_window.getSize());
    // The focus — what the panel leaves uncovered — is right of it. A
    // docked panel takes its strip from the plot; under a floating one the
    // plot goes on, so the canvas is the whole window.
    const float reserved = std::min(m_sidebar.reservedWidth(window.x), window.x - 1.0f);
    const sf::FloatRect focus{{reserved, 0.0f}, {std::max(1.0f, window.x - reserved), window.y}};
    if (m_sidebar.placement() == ui::Sidebar::Placement::Floating) {
        m_viewport.setCanvas({{0.0f, 0.0f}, window}, focus, keep);
    } else {
        m_viewport.setCanvas(focus, keep);
    }
}

bool Application::isOnPlot(sf::Vector2f position) const {
    // Decided by the position itself. ImGui's WantCaptureMouse is not used:
    // ImGui-SFML only learns the cursor position from mouse-move events
    // received while the window has focus, so until then it believes the
    // cursor is at (0, 0) — over the sidebar — and claims every event.
    const sf::Vector2f window(m_window.getSize());
    return m_viewport.contains(position) && !m_sidebar.covers(position, window) &&
           !m_themeSwitch.covers(position, window) && !isImGuiPopupOpen();
}

void Application::updateTitleBar() {
    // Asked every frame: the window buttons may move as the window enters or
    // leaves full screen, and the sidebar and the corner buttons follow them.
    m_titleBar = platform::measure_title_bar(m_window);
    const bool buttons = m_titleBar.windowButtons.size.x > 0.0f;
    m_sidebar.setWindowButtons(buttons ? std::optional(m_titleBar.windowButtons) : std::nullopt);
    m_themeSwitch.setRow(buttons ? std::optional(m_titleBar.windowButtons.getCenter().y) : std::nullopt);
}

void Application::updateTheme() {
    m_systemDark = platform::systemPrefersDark();
    m_themeSwitch.followSystem(m_systemDark);
    const bool dark = m_themeSwitch.isDark();
    if (m_dark == dark) {
        m_capturePending = false;  // switched back before it changed
        return;
    }
    if (m_dark && !m_themeTransition.isReady() && !m_captureFailed) {
        m_capturePending = true;  // first this frame, in the old theme, is captured
        return;
    }
    m_dark = dark;
    m_captureFailed = false;
    ui::setDarkTheme(dark);
    m_renderer.setTheme(plot::canvasTheme(dark));
    platform::setDarkTitleBar(m_window, dark);
    const sf::Vector2f window(m_window.getSize());
    // Dark spreads out from the button; light pulls the dark back into it.
    m_themeTransition.start(m_themeSwitch.center(window), window,
                            dark ? ThemeTransition::Direction::Outward : ThemeTransition::Direction::Inward,
                            kTransitionShadow * m_pixelScale);
}

void Application::renderWhileResizing() noexcept {
    if (m_busy || !m_window.isOpen()) return;
    // The window's edge waits for this frame: waiting for the screen's refresh
    // too would make it lag behind a fast mouse.
    setVerticalSync(false);
    m_scheduler.wake(now());
    renderFrame();
}

void Application::setVerticalSync(bool enabled) {
    if (m_verticalSync == enabled) return;
    m_verticalSync = enabled;
    m_window.setVerticalSyncEnabled(enabled);
}

void Application::renderFrame() {
    m_busy = true;
    const sf::Time dt = advanceFrameClock();
    updateAppearance();  // before any widget, so the whole frame has one theme
    ImGui::SFML::Update(m_window, dt);  // starts the interface's frame
    advanceAnimations(dt);
    const CursorTargets targets = findCursorTargets();
    drawInterface(targets, dt);
    drawPlot(targets, dt);
    m_window.display();
    m_busy = false;
}

sf::Time Application::advanceFrameClock() {
    const double time = now();
    if (m_scheduler.beginFrame(time, pace(time))) m_frameTimer.resume();
    return sf::seconds(static_cast<float>(m_frameTimer.next(m_frameClock.restart().asSeconds())));
}

void Application::updateAppearance() {
    updateTheme();
    updateTitleBar();
    // Entering or leaving full screen, or the title bar changing, may resize
    // the drawing area without a resize event.
    if (m_window.getSize() != m_drawnSize) onResize(m_window.getSize());
}

void Application::advanceAnimations(sf::Time dt) {
    m_viewport.update(dt.asSeconds());
    m_basis.update(dt.asSeconds());
    m_parameters.animate(dt.asSeconds());
    m_parameters.sync_with_graphs(m_graphs);
    if (!m_showBasisVectors && m_drag.vector()) m_drag.end();
}

Application::CursorTargets Application::findCursorTargets() {
    // What is under the mouse: a point of the plane in basis coordinates
    // and, maybe, a basis vector's tip or a curve point.
    CursorTargets targets{.view = transform(), .activeHandle = m_drag.vector()};
    const sf::Vector2f mouse(sf::Mouse::getPosition(m_window));
    const bool mouseOnPlot = m_window.hasFocus() && isOnPlot(mouse);

    // Curves and intersections for this view; cached, so a still frame
    // costs nothing.
    m_scene.update(m_graphs, targets.view);

    if (mouseOnPlot) {
        targets.cursor = ui::describePoint(targets.view.toCoordinates(mouse), targets.view.unitsPerPixel());
        if (!m_drag.isPanning() && !targets.activeHandle) targets.activeHandle = basisHandleAt(mouse);
        if (!m_drag.isPanning() && !targets.activeHandle) {
            targets.highlight = plot::findPointNear(m_graphs, m_scene, targets.view, mouse, kPickRadius * m_pixelScale);
        }
    }
    return targets;
}

void Application::drawInterface(const CursorTargets& targets, sf::Time dt) {
    // The pointing hand over what reacts to the mouse: the tips of î and ĵ,
    // and intersection markers, whose coordinates appear on hover.
    const bool overMarker = targets.highlight && targets.highlight->kind == plot::CurvePoint::Kind::Intersection;
    if (targets.activeHandle || overMarker) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    m_sidebar.draw({.graphs = m_graphs,
                    .parameters = m_parameters,
                    .viewport = m_viewport,
                    .basis = m_basis,
                    .showBasisVectors = m_showBasisVectors,
                    .cursor = targets.cursor,
                    .scene = &m_scene});
    m_themeSwitch.draw(dt.asSeconds(), sf::Vector2f(m_window.getSize()));
    m_parameters.sync_with_graphs(m_graphs);  // a formula or a slider may have changed
    updateCanvas();  // the sidebar may be sliding in or out
    ui::usePointerOverClickableItems();
    if (targets.highlight) {
        ui::drawHoverLabel(*targets.highlight,
                           ui::describePoint(targets.highlight->coordinates, targets.view.unitsPerPixel()));
    }
}

void Application::drawPlot(const CursorTargets& targets, sf::Time dt) {
    m_window.clear(plot::canvasTheme(m_dark.value_or(false)).background);
    // The sidebar may have changed the basis, a formula or a parameter: draw
    // the latest.
    const plot::PlotTransform latest = transform();
    m_scene.update(m_graphs, latest);
    m_renderer.draw(
        m_window, latest, m_graphs, m_scene, targets.highlight,
        {.are_vectors_visible = m_showBasisVectors, .active_vector = targets.activeHandle});
    ImGui::SFML::Render(m_window);  // the interface on top of the plot
    m_themeTransition.draw(m_window, dt.asSeconds());
    if (m_capturePending) {
        m_capturePending = false;
        m_captureFailed = !m_themeTransition.capture(m_window);
    }
}

}  // namespace gc
