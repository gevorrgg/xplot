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

/// How close (in logical points) the cursor must be to a curve to pick it.
constexpr float pick_radius = 10.0f;

/// How close (in logical points) the cursor must be to the tip of î or ĵ.
constexpr float handle_radius = 13.0f;

/// Width of the shadow the theme transition's circle casts, in logical points.
constexpr float transition_shadow = 28.0f;

/// Window size in logical points.
constexpr sf::Vector2u initial_size{1360, 860};
constexpr sf::Vector2u minimum_size{760, 480};
constexpr unsigned antialiasing = 4;

/// Longest sleeps between looking for events, in seconds: short enough for
/// input to feel immediate, and longer while the window cannot be seen.
constexpr double event_poll_seconds = 0.008;
constexpr double hidden_poll_seconds = 0.05;

/// How often a still window checks the system's theme, the title bar and the
/// display's scale, in seconds.
constexpr double surroundings_check_seconds = 0.25;

sf::RenderWindow create_window();
double now();
bool is_im_gui_popup_open();
bool is_sidebar_shortcut(const sf::Event::KeyPressed& key);

}  // namespace

Application::Application()
    : m_assets(gc::find_assets_directory()),
      m_window(create_window()),
      m_pixel_scale(platform::display_scale(m_window)),
      m_imgui(m_window),
      m_pinch_source(m_window),
      m_sidebar(platform::prefers_floating_sidebar() ? ui::Sidebar::Placement::Floating
                                                     : ui::Sidebar::Placement::Docked,
                std::string(platform::shortcut_modifier_name()) + "+B"),
      m_theme_switch(platform::prefers_floating_sidebar() ? ui::Sidebar::island_margin : 8.0f),
      m_renderer(m_assets / "fonts" / "Inter-Regular.ttf"),
      m_live_resize(m_window, [this] { render_while_resizing(); }) {
    apply_pixel_scale();  // before anything is laid out
    platform::open_at_size(m_window, initial_size, minimum_size, m_pixel_scale);
    platform::set_window_icon(m_window, m_assets / "icons" / "icon-256.png");

    // Draw under the title bar, so it changes with the theme like the rest.
    platform::extend_into_title_bar(m_window);
    update_title_bar();
    on_resize(m_window.getSize());  // the content now reaches the top of the window

    m_graphs.add();  // an empty field to type the first function in
}

int Application::run() {
    m_scheduler.wake(now());
    render_frame();  // whatever the system says yet, so the window does not open empty
    bool was_visible = true;
    while (true) {
        process_events();
        if (!m_window.isOpen()) return 0;
        set_vertical_sync(true);  // off while the window was being resized

        const bool is_visible = platform::is_window_visible(m_window);
        if (is_visible && (!was_visible || have_surroundings_changed())) m_scheduler.wake(now());
        was_visible = is_visible;
        if (!is_visible) {
            m_scheduler.pause();
            sf::sleep(sf::seconds(static_cast<float>(hidden_poll_seconds)));
            continue;
        }

        const double time = now();
        const double seconds_to_wait = m_scheduler.until_next_frame(time, choose_pace(time));
        if (seconds_to_wait <= 0.0) {
            render_frame();
        } else {
            sf::sleep(
                sf::seconds(static_cast<float>(std::min(seconds_to_wait, event_poll_seconds))));
        }
    }
}

void Application::render_while_resizing() noexcept {
    if (m_is_busy || !m_window.isOpen()) return;
    // The window's edge waits for this frame: waiting for the screen's refresh
    // too would make it lag behind a fast mouse.
    set_vertical_sync(false);
    m_scheduler.wake(now());
    render_frame();
}

void Application::apply_pixel_scale() {
    ui::apply_theme(m_pixel_scale);
    ui::set_context(
        {.fonts = ui::load_fonts(m_assets / "fonts", m_pixel_scale), .pixel_scale = m_pixel_scale});
    m_renderer.set_pixel_scale(m_pixel_scale);
    m_viewport.set_pixel_scale(m_pixel_scale);
}

void Application::update_title_bar() {
    // Asked every frame: the window buttons may move as the window enters or
    // leaves full screen, and the sidebar and the corner buttons follow them.
    m_title_bar = platform::measure_title_bar(m_window);
    const bool has_window_buttons = m_title_bar.window_buttons.size.x > 0.0f;
    m_sidebar.set_window_buttons(has_window_buttons ? std::optional(m_title_bar.window_buttons)
                                                    : std::nullopt);
    m_theme_switch.set_row(has_window_buttons
                               ? std::optional(m_title_bar.window_buttons.getCenter().y)
                               : std::nullopt);
}

void Application::on_resize(sf::Vector2u size) {
    m_drawn_size = size;
    m_window.setView(sf::View(sf::FloatRect({0.0f, 0.0f}, sf::Vector2f(size))));
    m_theme_transition.cancel();  // its picture has the old size
    // A window resized, or gone to or back from full screen, keeps the plot
    // centred where it was centred; only the sidebar sliding keeps it still.
    update_canvas(plot::Viewport::Keep::Centre);
}

void Application::render_frame() {
    m_is_busy = true;
    const sf::Time elapsed = advance_frame_clock();
    update_appearance();                     // before any widget, so the whole frame has one theme
    ImGui::SFML::Update(m_window, elapsed);  // starts the interface's frame
    advance_animations(elapsed);
    const CursorTargets targets = find_cursor_targets();
    draw_interface(targets, elapsed);
    draw_plot(targets, elapsed);
    m_window.display();
    m_is_busy = false;
}

void Application::process_events() {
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
            on_resize(resized->size);
        } else {
            handle_plot_input(*event);
        }
    }

    // Pinch gestures are gathered natively while the events above are polled.
    for (const platform::Pinch& pinch : m_pinch_source.take_pending()) {
        m_scheduler.wake(now());
        handle_pinch(pinch);
    }
}

void Application::set_vertical_sync(bool enabled) {
    if (m_is_vertical_sync_on == enabled) return;
    m_is_vertical_sync_on = enabled;
    m_window.setVerticalSyncEnabled(enabled);
}

bool Application::have_surroundings_changed() {
    if (m_window.getSize() != m_drawn_size) return true;
    const double time = now();
    if (time < m_next_surroundings_check) return false;
    m_next_surroundings_check = time + surroundings_check_seconds;
    const bool has_scale_changed = follow_display_scale();
    return has_scale_changed || platform::system_prefers_dark() != m_is_system_dark ||
           platform::measure_title_bar(m_window) != m_title_bar;
}

FrameScheduler::Pace Application::choose_pace(double time) const {
    // A button held down repeats (zoom), though the mouse does not move.
    const bool is_focused = m_window.hasFocus();
    const bool is_holding =
        is_focused && ImGui::IsAnyItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    const bool is_animating = m_viewport.is_animating() || m_basis.is_animating() ||
                              m_parameters.is_animating() || m_sidebar.is_animating() ||
                              m_theme_switch.is_animating() || m_theme_transition.is_running();
    const bool is_blinking = is_focused && ImGui::GetIO().WantTextInput;
    return m_scheduler.choose_pace(time, is_animating || is_holding, is_blinking);
}

void Application::update_canvas(plot::Viewport::Keep keep) {
    const sf::Vector2f window_size(m_window.getSize());
    // The focus — what the panel leaves uncovered — is right of it. A
    // docked panel takes its strip from the plot; under a floating one the
    // plot goes on, so the canvas is the whole window.
    const float sidebar_width =
        std::min(m_sidebar.reserved_width(window_size.x), window_size.x - 1.0f);
    const sf::FloatRect focus{{sidebar_width, 0.0f},
                              {std::max(1.0f, window_size.x - sidebar_width), window_size.y}};
    if (m_sidebar.placement() == ui::Sidebar::Placement::Floating) {
        m_viewport.set_canvas({{0.0f, 0.0f}, window_size}, focus, keep);
    } else {
        m_viewport.set_canvas(focus, keep);
    }
}

sf::Time Application::advance_frame_clock() {
    const double time = now();
    if (m_scheduler.begin_frame(time, choose_pace(time))) m_frame_timer.resume();
    return sf::seconds(
        static_cast<float>(m_frame_timer.smooth(m_frame_clock.restart().asSeconds())));
}

void Application::update_appearance() {
    update_theme();
    update_title_bar();
    // Entering or leaving full screen, or the title bar changing, may resize
    // the drawing area without a resize event.
    if (m_window.getSize() != m_drawn_size) on_resize(m_window.getSize());
}

void Application::advance_animations(sf::Time elapsed) {
    m_viewport.update(elapsed.asSeconds());
    m_basis.update(elapsed.asSeconds());
    m_parameters.animate(elapsed.asSeconds());
    m_parameters.sync_with_graphs(m_graphs);
    if (!m_show_basis_vectors && m_drag.vector()) m_drag.end();
}

Application::CursorTargets Application::find_cursor_targets() {
    // What is under the mouse: a point of the plane in basis coordinates
    // and, maybe, a basis vector's tip or a curve point.
    CursorTargets targets{.transform = transform(), .active_handle = m_drag.vector()};
    const sf::Vector2f mouse(sf::Mouse::getPosition(m_window));
    const bool is_mouse_on_plot = m_window.hasFocus() && is_on_plot(mouse);

    // Curves and intersections for this view; cached, so a still frame
    // costs nothing.
    m_scene.update(m_graphs, targets.transform);

    if (is_mouse_on_plot) {
        targets.cursor = ui::describe_point(targets.transform.to_coordinates(mouse),
                                            targets.transform.units_per_pixel());
        if (!m_drag.is_panning() && !targets.active_handle)
            targets.active_handle = basis_handle_at(mouse);
        if (!m_drag.is_panning() && !targets.active_handle) {
            targets.highlight = plot::find_point_near(m_graphs, m_scene, targets.transform, mouse,
                                                      pick_radius * m_pixel_scale);
        }
    }
    return targets;
}

void Application::draw_interface(const CursorTargets& targets, sf::Time elapsed) {
    // The pointing hand over what reacts to the mouse: the tips of î and ĵ,
    // and intersection markers, whose coordinates appear on hover.
    const bool is_over_marker =
        targets.highlight && targets.highlight->kind == plot::CurvePoint::Kind::Intersection;
    if (targets.active_handle || is_over_marker) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    m_sidebar.draw({.graphs = m_graphs,
                    .parameters = m_parameters,
                    .viewport = m_viewport,
                    .basis = m_basis,
                    .show_basis_vectors = m_show_basis_vectors,
                    .cursor = targets.cursor,
                    .scene = &m_scene});
    m_theme_switch.draw(elapsed.asSeconds(), sf::Vector2f(m_window.getSize()));
    m_parameters.sync_with_graphs(m_graphs);  // a formula or a slider may have changed
    update_canvas();                          // the sidebar may be sliding in or out
    ui::use_pointer_over_clickable_items();
    if (targets.highlight) {
        ui::draw_hover_label(*targets.highlight,
                             ui::describe_point(targets.highlight->coordinates,
                                                targets.transform.units_per_pixel()));
    }
}

void Application::draw_plot(const CursorTargets& targets, sf::Time elapsed) {
    m_window.clear(plot::canvas_theme(m_is_dark.value_or(false)).background);
    // The sidebar may have changed the basis, a formula or a parameter: draw
    // the latest.
    const plot::PlotTransform latest_transform = transform();
    m_scene.update(m_graphs, latest_transform);
    m_renderer.draw(
        m_window, latest_transform, m_graphs, m_scene, targets.highlight,
        {.are_vectors_visible = m_show_basis_vectors, .active_vector = targets.active_handle});
    ImGui::SFML::Render(m_window);  // the interface on top of the plot
    m_theme_transition.draw(m_window, elapsed.asSeconds());
    if (m_is_capture_pending) {
        m_is_capture_pending = false;
        m_has_capture_failed = !m_theme_transition.capture(m_window);
    }
}

void Application::handle_plot_input(const sf::Event& event) {
    if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>()) {
        handle_mouse_press(*press);
    } else if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>()) {
        if (release->button == sf::Mouse::Button::Left) m_drag.end();
    } else if (const auto* move = event.getIf<sf::Event::MouseMoved>()) {
        // Shift turns the snapping off. (ImGui tracks the modifiers from key
        // events; polling the keyboard would need extra permissions on macOS.)
        m_drag.move_to(sf::Vector2f(move->position), !ImGui::GetIO().KeyShift);
    } else if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        handle_mouse_wheel(*wheel);
    } else if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        handle_key_press(*key);
    }
}

void Application::handle_pinch(const platform::Pinch& pinch) {
    if (!is_on_plot(pinch.position)) return;

    // Applied immediately, not animated, so the plot follows the fingers.
    if (pinch.fingers) {
        // Each axis zooms by how far the fingers spread along it: sideways
        // zooms X, up and down zooms Y, diagonally both.
        const plot::Vec2d factors = plot::zoom::compute_pinch_factors(
            plot::Vec2d(pinch.fingers->before), plot::Vec2d(pinch.fingers->after));
        m_viewport.zoom_immediately(pinch.position, factors);
    } else {
        // Direction unknown: uniform. log(1 + m) because the fingers' spread
        // changed by the factor 1 + m, and the scale follows it exactly.
        const double exponent = std::log1p(pinch.magnification) * plot::zoom::pinch_gain;
        m_viewport.zoom_immediately(pinch.position, plot::zoom::compute_factor(exponent));
    }
}

bool Application::follow_display_scale() {
    const float new_scale = platform::display_scale(m_window);
    if (new_scale == m_pixel_scale) return false;
    const float old_scale = std::exchange(m_pixel_scale, new_scale);
    m_drag.end();  // its positions are in the old pixels
    apply_pixel_scale();
    platform::adapt_to_scale(m_window, minimum_size, old_scale, new_scale);
    update_title_bar();
    on_resize(m_window.getSize());
    return true;
}

void Application::update_theme() {
    m_is_system_dark = platform::system_prefers_dark();
    m_theme_switch.follow_system(m_is_system_dark);
    const bool is_dark = m_theme_switch.is_dark();
    if (m_is_dark == is_dark) {
        m_is_capture_pending = false;  // switched back before it changed
        return;
    }
    if (m_is_dark && !m_theme_transition.is_ready() && !m_has_capture_failed) {
        m_is_capture_pending = true;  // first this frame, in the old theme, is captured
        return;
    }
    m_is_dark = is_dark;
    m_has_capture_failed = false;
    ui::set_dark_theme(is_dark);
    m_renderer.set_theme(plot::canvas_theme(is_dark));
    platform::set_dark_title_bar(m_window, is_dark);
    const sf::Vector2f window_size(m_window.getSize());
    // Dark spreads out from the button; light pulls the dark back into it.
    m_theme_transition.start(
        m_theme_switch.center(window_size), window_size,
        is_dark ? ThemeTransition::Direction::Outward : ThemeTransition::Direction::Inward,
        transition_shadow * m_pixel_scale);
}

bool Application::is_on_plot(sf::Vector2f position) const {
    // Decided by the position itself. ImGui's WantCaptureMouse is not used:
    // ImGui-SFML only learns the cursor position from mouse-move events
    // received while the window has focus, so until then it believes the
    // cursor is at (0, 0) — over the sidebar — and claims every event.
    const sf::Vector2f window_size(m_window.getSize());
    return m_viewport.contains(position) && !m_sidebar.covers(position, window_size) &&
           !m_theme_switch.covers(position, window_size) && !is_im_gui_popup_open();
}

std::optional<plot::BasisVector> Application::basis_handle_at(sf::Vector2f mouse) const {
    if (!m_show_basis_vectors) return std::nullopt;
    return plot::find_basis_handle_near(transform(), mouse, handle_radius * m_pixel_scale);
}

void Application::handle_mouse_press(const sf::Event::MouseButtonPressed& press) {
    const sf::Vector2f position(press.position);
    if (press.button == sf::Mouse::Button::Left && is_on_window_drag_strip(position)) {
        platform::drag_window(m_window);
        // The drag swallows the release: tell ImGui the button is up.
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        return;
    }
    if (press.button == sf::Mouse::Button::Left && is_on_plot(position)) {
        m_drag.begin(position, basis_handle_at(position));
    }
}

void Application::handle_mouse_wheel(const sf::Event::MouseWheelScrolled& wheel) {
    const sf::Vector2f position(wheel.position);
    if (wheel.wheel == sf::Mouse::Wheel::Vertical && is_on_plot(position)) {
        m_viewport.zoom(position, plot::zoom::compute_factor(wheel.delta *
                                                             plot::zoom::exponent_per_wheel_notch));
    }
}

void Application::handle_key_press(const sf::Event::KeyPressed& key) {
    // Even while typing: no text field uses the shortcut.
    if (is_sidebar_shortcut(key)) {
        m_sidebar.toggle();
        return;
    }
    if (ImGui::GetIO().WantCaptureKeyboard) return;  // typing in a text field
    const sf::Vector2f center = m_viewport.focus_center();
    switch (key.code) {
        case sf::Keyboard::Key::Home:
            m_viewport.reset();
            break;
        case sf::Keyboard::Key::Equal:
        case sf::Keyboard::Key::Add:
            m_viewport.zoom(center, plot::zoom::compute_factor(plot::zoom::exponent_per_step));
            break;
        case sf::Keyboard::Key::Hyphen:
        case sf::Keyboard::Key::Subtract:
            m_viewport.zoom(center, plot::zoom::compute_factor(-plot::zoom::exponent_per_step));
            break;
        default:
            break;
    }
}

bool Application::is_on_window_drag_strip(sf::Vector2f position) const {
    // The strip the app draws under the title bar still moves the window,
    // where nothing clickable is.
    return position.y < m_title_bar.height && !ImGui::IsAnyItemHovered() && !is_im_gui_popup_open();
}

namespace {

sf::RenderWindow create_window() {
    constexpr std::string_view title = "XPlot";

    sf::ContextSettings settings;
    settings.antiAliasingLevel = antialiasing;

    sf::RenderWindow window(sf::VideoMode(initial_size),
                            sf::String::fromUtf8(title.begin(), title.end()), sf::Style::Default,
                            sf::State::Windowed, settings);
    return window;
}

/// Seconds on a clock that never jumps.
double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

/// True while an ImGui popup (e.g. the color picker) is open; it may overlap
/// the plot and should receive the mouse instead.
bool is_im_gui_popup_open() {
    return ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
}

/// Cmd+B on macOS (Ctrl+B elsewhere): show or hide the sidebar. The
/// physical key counts, so it works in any layout (in a Russian one, B
/// types "и").
bool is_sidebar_shortcut(const sf::Event::KeyPressed& key) {
    const bool is_key_b =
        key.scancode == sf::Keyboard::Scancode::B || key.code == sf::Keyboard::Key::B;
    return is_key_b && (key.system || key.control);
}

}  // namespace
}  // namespace gc
