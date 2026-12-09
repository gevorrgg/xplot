#pragma once

/// @file Application.hpp
/// @brief The main window and its event loop.

#include "app/FrameTimer.hpp"
#include "app/ThemeTransition.hpp"
#include "concurrency/ThreadPool.hpp"
#include "platform/Appearance.hpp"
#include "platform/PinchGesture.hpp"
#include "plot/AnimatedBasis.hpp"
#include "plot/GraphList.hpp"
#include "plot/Parameters.hpp"
#include "plot/PlotRenderer.hpp"
#include "plot/PlotTransform.hpp"
#include "plot/Scene.hpp"
#include "plot/Viewport.hpp"
#include "ui/Fonts.hpp"
#include "ui/ImGuiSession.hpp"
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
    void processEvents();
    void handlePlotInput(const sf::Event& event);
    void handlePinch(const platform::Pinch& pinch);
    void dragBasisVector(plot::BasisVector which, sf::Vector2f mouse);

    /// Pulls @p tip (world coordinates) onto a round coordinate when it is
    /// within a few pixels of one, per axis; elsewhere it moves freely.
    [[nodiscard]] plot::Vec2d snapToRoundValues(plot::Vec2d tip) const;
    void onResize(sf::Vector2u size);
    void renderFrame();

    /// Sets the plot's canvas and focus from the window size and the
    /// sidebar's placement.
    void updateCanvas();

    /// True if a mouse event at @p position belongs to the plot: inside the
    /// canvas, not over the sidebar, and no popup open.
    [[nodiscard]] bool isOnPlot(sf::Vector2f position) const;

    /// Follows the system's appearance and the theme button: switches the
    /// interface, the plot and the title bar when the theme changes. A
    /// change waits one frame, drawn in the old theme and captured, so the
    /// new theme can spread over it from the button (ThemeTransition).
    void updateTheme();

    /// The current mapping from basis coordinates to the screen.
    [[nodiscard]] plot::PlotTransform transform() const { return {m_viewport, m_basis.current()}; }

    /// The basis vector whose tip is under @p mouse, if the tips are shown.
    [[nodiscard]] std::optional<plot::BasisVector> basisHandleAt(sf::Vector2f mouse) const;

    std::filesystem::path m_assets;
    sf::RenderWindow m_window;
    float m_pixelScale;        ///< physical pixels per logical point (2 on Retina / 4K)
    platform::TitleBar m_titleBar;  ///< the title bar drawn under (macOS); empty elsewhere
    ui::ImGuiSession m_imgui;  // must be created after the window, destroyed before it
    platform::PinchGestureSource m_pinch;
    ui::Fonts m_fonts;
    ui::Sidebar m_sidebar;
    ui::ThemeSwitch m_themeSwitch;
    std::optional<bool> m_dark;  ///< the theme everything is drawn in; none before the first frame
    ThemeTransition m_themeTransition;
    bool m_capturePending = false;  ///< take a picture of this frame: the theme changes next
    bool m_captureFailed = false;   ///< the picture could not be taken: switch without a transition
    plot::PlotRenderer m_renderer;
    concurrency::ThreadPool m_threads;

    plot::GraphList m_graphs;
    plot::Parameters m_parameters;
    plot::Viewport m_viewport;
    plot::AnimatedBasis m_basis;
    plot::Scene m_scene{m_threads};
    bool m_showBasisVectors = false;  ///< î and ĵ on the plot; off until asked for

    std::optional<sf::Vector2f> m_dragAnchor;           ///< last mouse position while panning
    std::optional<plot::BasisVector> m_draggedVector;   ///< basis vector being dragged
    sf::Vector2f m_grabOffset;  ///< from the mouse to the dragged tip, so the tip does not jump
    sf::Clock m_frameClock;
    FrameTimer m_frameTimer;  ///< steadies the time animations advance by
};

}  // namespace gc
