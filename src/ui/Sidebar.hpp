#pragma once

/// @file Sidebar.hpp
/// @brief The left panel: the list of functions, the basis, examples and help.

#include "plot/AnimatedBasis.hpp"
#include "plot/GraphList.hpp"
#include "plot/Parameters.hpp"
#include "plot/Viewport.hpp"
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
class Sidebar {
public:
    /// Width of the panel in logical points; the plot uses the rest.
    static constexpr float kWidth = 320.0f;

    /// Time to slide in or out, in seconds. The motion eases in and out
    /// (cubic), so it starts and stops gently.
    static constexpr double kRevealSeconds = 0.45;

    /// Gap between a floating panel and the window edges, in logical points.
    static constexpr float kIslandMargin = 10.0f;

    enum class Placement {
        Docked,    ///< full height against the left edge, opaque
        Floating,  ///< an inset rounded island; the plot shows through and around it
    };

    /// @param placement      docked to the edge or floating as an island.
    /// @param toggleShortcut how the show/hide shortcut is written on this
    ///                       platform, for tooltips (e.g. "Cmd+B").
    Sidebar(Placement placement, std::string toggleShortcut)
        : m_placement(placement), m_toggleShortcut(std::move(toggleShortcut)) {}

    [[nodiscard]] Placement placement() const { return m_placement; }

    /// Where the window's close, minimise and zoom buttons are drawn over the
    /// app, in pixels (platform::extendIntoTitleBar()), or none. The floating
    /// panel then holds them in its top left corner, as macOS sidebars do:
    /// the hide button goes at the right end of their row and the title
    /// below them; while hidden, the button that shows it is next to them.
    void setWindowButtons(std::optional<sf::FloatRect> buttons) { m_windowButtons = buttons; }

    /// Hides the panel if it is shown and shows it if hidden, animated.
    void toggle() { m_shown = !m_shown; }
    [[nodiscard]] bool isShown() const { return m_shown; }

    /// Where the panel is in a window of @p windowSize, in physical pixels;
    /// while sliding out it moves left past the window edge.
    [[nodiscard]] sf::FloatRect bounds(sf::Vector2f windowSize) const;

    /// True if @p point is on the panel or, while it is hidden, on the
    /// button that shows it: input there is not for the plot.
    [[nodiscard]] bool covers(sf::Vector2f point, sf::Vector2f windowSize) const;

    /// How much of the window's left side the panel takes away from the
    /// plot's focus: its width plus, when floating, the margins around it —
    /// scaled down as it slides out.
    [[nodiscard]] float reservedWidth() const {
        const float full = m_placement == Placement::Floating ? px(kWidth + 2.0f * kIslandMargin) : px(kWidth);
        return full * revealed();
    }

    /// Draws the panel and applies the user's edits.
    /// @param graphs           the functions, edited in place.
    /// @param parameters       the values of the formulas' parameters.
    /// @param viewport         the camera, for the zoom buttons and Reset.
    /// @param basis            the coordinate basis, for its editor and presets.
    /// @param showBasisVectors whether î and ĵ are drawn on the plot.
    /// @param cursor           the point under the mouse in basis coordinates, if any.
    void draw(plot::GraphList& graphs, plot::Parameters& parameters, plot::Viewport& viewport,
              plot::AnimatedBasis& basis, bool& showBasisVectors, std::optional<plot::Vec2d> cursor);

private:
    void drawHeader();
    void drawShowButton();
    void advanceReveal(double dtSeconds);

    /// How far the panel is shown, eased: 0 hidden … 1 fully shown.
    [[nodiscard]] float revealed() const;

    /// The button that shows the hidden panel.
    [[nodiscard]] sf::FloatRect showButtonBounds() const;

    Placement m_placement;
    std::string m_toggleShortcut;

    std::optional<sf::FloatRect> m_windowButtons;  ///< in pixels, when drawn over the app
    bool m_shown = true;    ///< where the panel is heading
    double m_reveal = 1.0;  ///< animation progress, 0 hidden … 1 shown (linear in time)

    ScrollState m_scroll;
    FunctionList m_functions;
    BasisEditor m_basisEditor;
};

}  // namespace gc::ui
