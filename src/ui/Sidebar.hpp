#pragma once

/// @file Sidebar.hpp
/// @brief The left panel: the list of functions, the basis, examples and help.

#include "plot/graphs/GraphList.hpp"
#include "plot/graphs/Parameters.hpp"
#include "plot/view/AnimatedBasis.hpp"
#include "plot/view/Viewport.hpp"
#include "ui/PointText.hpp"
#include "ui/sidebar/BasisEditor.hpp"
#include "ui/sidebar/FunctionList.hpp"
#include "ui/widgets/Containers.hpp"
#include "ui/widgets/Context.hpp"

#include <SFML/Graphics/Rect.hpp>

#include <optional>
#include <string>
#include <utility>

namespace gc::ui {

/// The panel where the user types functions and chooses the basis.
///
/// From top to bottom: the header, then a scrolling list — the functions
/// (FunctionList), the sliders of their parameters (ParameterList), the
/// coordinate basis (BasisEditor), examples and the syntax reference — and a footer pinned to the bottom with the view
/// buttons and the cursor position.
///
/// The panel is either docked to the left window edge or, on macOS, floats
/// as a rounded island inset from the edges, with the plot showing through
/// it (Placement). It can be hidden (toggle(), the button in its header, or
/// Cmd+B / Ctrl+B): it slides out to the left and fades, and a small button in
/// the corner brings it back.
///
/// Its width behaves as in VS Code: resizing the window leaves it alone, and
/// dragging the panel's right edge changes it. Dragged well past the minimum
/// the panel hides, and dragged back in the same motion it returns; a double
/// click on the edge restores the default width.
class Sidebar {
public:
    /// Width of the panel until the user changes it, in logical points.
    static constexpr float default_width = 320.0f;

    /// The narrowest the panel gets, in logical points: any narrower, a
    /// parameter's value field would not fit. Dragging the edge to less than
    /// half of it hides the panel.
    static constexpr float min_width = 300.0f;

    /// What the panel always leaves to the plot, in logical points.
    static constexpr float min_plot_width = 300.0f;

    /// Time to slide in or out, in seconds. The motion eases in and out
    /// (cubic), so it starts and stops gently.
    static constexpr double reveal_seconds = 0.45;

    /// Gap between a floating panel and the window edges, in logical points.
    static constexpr float island_margin = 10.0f;

    /// How the panel sits in the window.
    enum class Placement {
        Docked,    ///< full height against the left edge, opaque
        Floating,  ///< an inset rounded island; the plot shows through and around it
    };

    /// @param placement      docked to the edge or floating as an island.
    /// @param toggle_shortcut how the show/hide shortcut is written on this
    ///                       platform, for tooltips (e.g. "Cmd+B").
    Sidebar(Placement placement, std::string toggle_shortcut)
        : m_placement(placement), m_toggle_shortcut(std::move(toggle_shortcut)) {}

    [[nodiscard]] Placement placement() const { return m_placement; }  ///< docked or floating, as constructed

    /// Where the window's close, minimise and zoom buttons are drawn over the
    /// app, in pixels (platform::extend_into_title_bar()), or none. The floating
    /// panel then holds them in its top left corner, as macOS sidebars do:
    /// the hide button goes at the right end of their row and the title
    /// below them; while hidden, the button that shows it is next to them.
    void set_window_buttons(std::optional<sf::FloatRect> buttons) { m_window_buttons = buttons; }

    /// Hides the panel if it is shown and shows it if hidden, animated.
    void toggle() { m_is_shown = !m_is_shown; }
    /// True if the panel is shown or sliding in; false once it starts to hide.
    [[nodiscard]] bool is_shown() const { return m_is_shown; }

    /// True while the panel is sliding in or out.
    [[nodiscard]] bool is_animating() const {
        return m_is_shown ? m_reveal_progress < 1.0 : m_reveal_progress > 0.0;
    }

    /// Width of the panel in a window @p window_width wide, both in physical
    /// pixels: the width the user chose, or less while the window is too
    /// narrow for it.
    [[nodiscard]] float width(float window_width) const;

    /// Where the panel is in a window of @p window_size, in physical pixels;
    /// while sliding out it moves left past the window edge.
    [[nodiscard]] sf::FloatRect bounds(sf::Vector2f window_size) const;

    /// True if @p point is on the panel, on the edge that resizes it (or it
    /// is being resized) or, while it is hidden, on the
    /// button that shows it: input there is not for the plot.
    [[nodiscard]] bool covers(sf::Vector2f point, sf::Vector2f window_size) const;

    /// How much of the left side of a window @p window_width wide the panel
    /// takes away from the plot's focus: its width plus, when floating, the
    /// margins around it — scaled down as it slides out.
    [[nodiscard]] float reserved_width(float window_width) const;

    /// What the panel shows and edits in one frame.
    struct Model {
        plot::GraphList& graphs;             ///< the functions, edited in place
        plot::Parameters& parameters;        ///< the values of the formulas' parameters
        plot::Viewport& viewport;            ///< the camera, for the zoom buttons and Reset
        plot::AnimatedBasis& basis;          ///< the coordinate basis, for its editor and presets
        bool& show_basis_vectors;            ///< whether î and ĵ are drawn on the plot
        std::optional<PointText> cursor = std::nullopt;  ///< the point under the mouse in basis coordinates, if any
        const plot::Scene* scene = nullptr;  ///< the computed curves, for hints about them; may be null
    };

    /// Draws the panel and applies the user's edits to @p model.
    void draw(const Model& model);

private:
    void draw_header();
    void draw_show_button();

    /// The strip along the panel's right edge that resizes it.
    void draw_edge(sf::Vector2f window_size);
    void drag_edge(sf::Vector2f window_size);
    [[nodiscard]] sf::FloatRect edge_bounds(sf::Vector2f window_size) const;
    void advance_reveal(double elapsed_seconds);

    /// How far the panel is shown, eased: 0 hidden … 1 fully shown.
    [[nodiscard]] float revealed_fraction() const;

    /// The button that shows the hidden panel.
    [[nodiscard]] sf::FloatRect show_button_bounds() const;

    Placement m_placement;
    std::string m_toggle_shortcut;

    std::optional<sf::FloatRect> m_window_buttons;  ///< in pixels, when drawn over the app
    bool m_is_shown = true;                        ///< where the panel is heading
    double m_reveal_progress = 1.0;  ///< animation progress, 0 hidden … 1 shown (linear in time)

    float m_width = default_width;     ///< chosen by the user, in logical points
    std::optional<float> m_edge_grab;  ///< while resizing: from the panel's right edge to the mouse
    double m_edge_hover_seconds = 0.0;  ///< seconds the mouse has been on the edge
    float m_edge_glow = 0.0f;           ///< the edge's highlight, 0 hidden … 1 shown

    ScrollState m_scroll;
    FunctionList m_functions;
    BasisEditor m_basis_editor;
};

}  // namespace gc::ui
