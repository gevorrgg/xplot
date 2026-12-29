#pragma once

/// @file Application.hpp
/// @brief The main window and its event loop.

#include "app/FrameScheduler.hpp"
#include "app/FrameTimer.hpp"
#include "app/ThemeTransition.hpp"
#include "concurrency/ThreadPool.hpp"
#include "platform/Appearance.hpp"
#include "platform/LiveResize.hpp"
#include "platform/PinchGesture.hpp"
#include "plot/Picking.hpp"
#include "plot/Scene.hpp"
#include "plot/graphs/GraphList.hpp"
#include "plot/graphs/Parameters.hpp"
#include "plot/rendering/PlotRenderer.hpp"
#include "plot/view/AnimatedBasis.hpp"
#include "plot/view/PlotDrag.hpp"
#include "plot/view/PlotTransform.hpp"
#include "plot/view/Viewport.hpp"
#include "ui/ImGuiSession.hpp"
#include "ui/PointText.hpp"
#include "ui/Sidebar.hpp"
#include "ui/ThemeSwitch.hpp"

#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/System/Clock.hpp>
#include <SFML/Window/Event.hpp>

#include <filesystem>
#include <optional>

namespace gc {

/// Owns the window, the model and the views, and runs the main loop.
///
/// Frames are drawn on demand (FrameScheduler): after input and while
/// something moves, and not at all while the window cannot be seen.
///
/// Each frame: process input → follow the system's light or dark theme →
/// advance the zoom, basis and parameter animations →
/// update the scene (curves and intersections, in parallel on the thread
/// pool) → build the UI → draw the plot → draw the UI on top.
///
/// Dragging on the plot pans the view, except when it starts on the tip of
/// î or ĵ: then it moves that basis vector.
class Application {
public:
    /// Opens the window and loads all resources.
    /// @throws std::runtime_error / sf::Exception if resources are missing.
    Application();

    /// Runs until the window is closed. Returns the process exit code.
    int run();

private:
    void process_events();
    void handle_plot_input(const sf::Event& event);
    void handle_mouse_press(const sf::Event::MouseButtonPressed& press);
    void handle_mouse_wheel(const sf::Event::MouseWheelScrolled& wheel);
    void handle_key_press(const sf::Event::KeyPressed& key);
    /// True if a click at @p position drags the window: on the strip under
    /// the title bar, with nothing clickable there.
    [[nodiscard]] bool is_on_window_drag_strip(sf::Vector2f position) const;
    void handle_pinch(const platform::Pinch& pinch);
    void on_resize(sf::Vector2u size);
    void render_frame();

    /// What the mouse is over in this frame, and the view it was found in.
    struct CursorTargets {
        plot::PlotTransform transform;
        std::optional<ui::PointText> cursor = std::nullopt;            ///< the point under the mouse, if on the plot
        std::optional<plot::BasisVector> active_handle =
            std::nullopt;  ///< the tip being dragged or pointed at
        std::optional<plot::CurvePoint> highlight = std::nullopt;      ///< the curve point or marker pointed at
    };

    // The steps of render_frame().
    /// Starts the frame's clock; returns the time the animations advance by.
    sf::Time advance_frame_clock();
    /// The theme, the title bar and the size of the drawing area.
    void update_appearance();
    void advance_animations(sf::Time elapsed);
    /// Brings the scene up to date for the current view and finds what the
    /// mouse is over.
    [[nodiscard]] CursorTargets find_cursor_targets();
    void draw_interface(const CursorTargets& targets, sf::Time elapsed);
    /// Draws the latest scene with the interface over it, ready to present.
    void draw_plot(const CursorTargets& targets, sf::Time elapsed);

    /// Looks for what changes without an event: the system's theme, the
    /// window's size, its title bar and the scale of its display. True if
    /// there is something new to draw.
    [[nodiscard]] bool have_surroundings_changed();

    /// How often to draw now.
    [[nodiscard]] FrameScheduler::Pace choose_pace(double now) const;

    /// Hands m_pixel_scale to everything sized in pixels, rebuilding the fonts:
    /// the only list of what depends on it. Call between frames.
    void apply_pixel_scale();

    /// Adapts the window and the interface if the window is now on a display
    /// with another scale. True if it is.
    bool follow_display_scale();

    /// Draws a frame from inside the system's own loop while the window is
    /// being resized (platform::LiveResize).
    void render_while_resizing() noexcept;

    /// Turns waiting for the screen's refresh on or off, if it is not already.
    void set_vertical_sync(bool enabled);

    /// Sets the plot's canvas and focus from the window size and the
    /// sidebar's placement.
    void update_canvas(plot::Viewport::Keep keep = plot::Viewport::Keep::ScreenPositions);

    /// True if a mouse event at @p position belongs to the plot: inside the
    /// canvas, not over the sidebar, and no popup open.
    [[nodiscard]] bool is_on_plot(sf::Vector2f position) const;

    /// Lays the sidebar and the corner buttons out around the window
    /// buttons, wherever they are now (none in full screen).
    void update_title_bar();

    /// Follows the system's appearance and the theme button: switches the
    /// interface, the plot and the title bar when the theme changes. A
    /// change waits one frame, drawn in the old theme and captured, so the
    /// new theme can spread over it from the button (ThemeTransition).
    void update_theme();

    /// The current mapping from basis coordinates to the screen.
    [[nodiscard]] plot::PlotTransform transform() const { return {m_viewport, m_basis.current()}; }

    /// The basis vector whose tip is under @p mouse, if the tips are shown.
    [[nodiscard]] std::optional<plot::BasisVector> basis_handle_at(sf::Vector2f mouse) const;

    std::filesystem::path m_assets;
    sf::RenderWindow m_window;
    float m_pixel_scale;             ///< physical pixels per logical point (2 on Retina / 4K)
    platform::TitleBar m_title_bar;  ///< the title bar drawn under (macOS); empty elsewhere
    sf::Vector2u m_drawn_size;       ///< the size the view and the canvas were last set for
    ui::ImGuiSession m_imgui;  // must be created after the window, destroyed before it
    platform::PinchGestureSource m_pinch_source;
    ui::Sidebar m_sidebar;
    ui::ThemeSwitch m_theme_switch;
    bool m_is_system_dark = false;  ///< the system's appearance in the last frame
    std::optional<bool>
        m_is_dark;  ///< the theme everything is drawn in; none before the first frame
    ThemeTransition m_theme_transition;
    bool m_is_capture_pending = false;  ///< take a picture of this frame: the theme changes next
    bool m_has_capture_failed =
        false;  ///< the picture could not be taken: switch without a transition
    plot::PlotRenderer m_renderer;
    concurrency::ThreadPool m_threads;

    plot::GraphList m_graphs;
    plot::Parameters m_parameters;
    plot::Viewport m_viewport;
    plot::AnimatedBasis m_basis;
    plot::Scene m_scene{m_threads};
    bool m_show_basis_vectors = false;  ///< î and ĵ on the plot; off until asked for

    plot::PlotDrag m_drag{m_viewport, m_basis};
    FrameScheduler m_scheduler;
    double m_next_surroundings_check =
        0.0;  ///< when have_surroundings_changed() asks the system again
    sf::Clock m_frame_clock;
    FrameTimer m_frame_timer;  ///< steadies the time animations advance by
    bool m_is_vertical_sync_on = false;
    bool m_is_busy =
        true;  ///< starting up or inside render_frame(): not the time to draw another frame
    platform::LiveResize m_live_resize;  // last: it draws with everything above
};

}  // namespace gc
