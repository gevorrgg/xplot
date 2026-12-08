#pragma once

/// @file Sidebar.hpp
/// @brief The left panel: the list of functions, examples and help.

#include "plot/AnimatedBasis.hpp"
#include "plot/GraphList.hpp"
#include "plot/Viewport.hpp"
#include "ui/Fonts.hpp"

#include <SFML/Graphics/Rect.hpp>

#include <optional>
#include <string>
#include <utility>

namespace gc::ui {

/// The panel where the user types functions and chooses the basis.
///
/// Each graph is shown as a card: a color dot (click — change color), the
/// input field, an eye (show/hide), a delete button and a typeset preview of
/// the formula or the parse error. Pressing Enter in a field adds a new
/// empty function below and moves the cursor there.
///
/// The "Coordinate basis" section edits î and ĵ: their components can be
/// typed, presets animate to common bases, the plane can be rotated by an
/// angle, and the determinant tells how the basis changes areas and
/// orientation.
///
/// The panel is either docked to the left window edge or, on macOS, floats
/// as a rounded island inset from the edges, with the plot showing through
/// it (Placement). It can be hidden (toggle(), the button in its header, or
/// Cmd+B / Ctrl+B): it slides out to the left and fades, and a small button in
/// the corner brings it back. Its list scrolls smoothly: wheel and trackpad
/// input moves a target, and the view glides towards it. The scrollbar is
/// hidden until the cursor comes near it.
class Sidebar {
public:
    /// Width of the panel in logical points; the plot uses the rest.
    static constexpr float kWidth = 320.0f;

    /// Time to slide in or out, in seconds.
    static constexpr double kRevealSeconds = 0.25;

    /// Time constant of smooth scrolling: after this long 63 % of the
    /// remaining distance is covered.
    static constexpr double kScrollSeconds = 0.075;

    /// Gap between a floating panel and the window edges, in logical points.
    static constexpr float kIslandMargin = 10.0f;

    enum class Placement {
        Docked,    ///< full height against the left edge, opaque
        Floating,  ///< an inset rounded island; the plot shows through and around it
    };

    /// @param fonts      the interface and formula fonts; must outlive the sidebar.
    /// @param pixelScale physical pixels per logical point (2 on Retina / 4K).
    /// @param placement  docked to the edge or floating as an island.
    /// @param toggleShortcut how the show/hide shortcut is written on this
    ///                       platform, for tooltips (e.g. "Cmd+B").
    Sidebar(const Fonts& fonts, float pixelScale, Placement placement, std::string toggleShortcut)
        : m_fonts(fonts), m_pixelScale(pixelScale), m_placement(placement),
          m_toggleShortcut(std::move(toggleShortcut)) {}

    [[nodiscard]] Placement placement() const { return m_placement; }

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
    /// @param viewport         the camera, for the zoom buttons and Reset.
    /// @param basis            the coordinate basis, for its editor and presets.
    /// @param showBasisVectors whether î and ĵ are drawn on the plot.
    /// @param cursor           the point under the mouse in basis coordinates, if any.
    void draw(plot::GraphList& graphs, plot::Viewport& viewport, plot::AnimatedBasis& basis,
              bool& showBasisVectors, std::optional<plot::Vec2d> cursor);

private:
    /// What the user asked for while the list was being drawn. Edits that
    /// change the list are applied after the loop over it has finished.
    struct PendingEdits {
        std::optional<std::size_t> removeIndex;
        bool addEmpty = false;
    };

    void drawHeader();
    void drawGraphCard(plot::Graph& graph, std::size_t index, PendingEdits& edits);
    void drawCardAccent(const plot::Graph& graph) const;
    void drawColorSwatch(plot::Graph& graph) const;
    void drawVisibilityToggle(plot::Graph& graph) const;
    void drawFormulaPreview(const plot::Graph& graph) const;
    void drawAddButton(PendingEdits& edits) const;
    void drawExamples(plot::GraphList& graphs) const;
    void drawSyntaxHelp() const;
    void drawBasisEditor(plot::AnimatedBasis& basis, bool& showBasisVectors);
    void drawBasisVectorInput(plot::AnimatedBasis& basis, plot::BasisVector which);
    void drawBasisPresets(plot::AnimatedBasis& basis);
    void drawRotation(plot::AnimatedBasis& basis);
    void setAngleUnit(bool radians);
    void drawFooter(plot::Viewport& viewport, std::optional<plot::Vec2d> cursor) const;

    /// Converts a size in logical points to physical pixels.
    [[nodiscard]] float px(float points) const { return points * m_pixelScale; }

    void drawIslandShadow(const sf::FloatRect& island, float alpha) const;
    void drawShowButton();
    bool sidebarToggleButton(const char* id, const char* tip) const;
    void advanceReveal(double dtSeconds);
    void scrollSmoothly();
    void updateScrollbarVisibility();

    /// How far the panel is shown, eased: 0 hidden … 1 fully shown.
    [[nodiscard]] float revealed() const;

    /// The button that shows the hidden panel.
    [[nodiscard]] sf::FloatRect showButtonBounds() const;

    Fonts m_fonts;
    float m_pixelScale;
    Placement m_placement;
    std::string m_toggleShortcut;
    std::optional<plot::GraphId> m_focusRequest;
    std::optional<plot::BasisError> m_basisError;  ///< why the last edit of î or ĵ was refused

    std::string m_angleText = "30";   ///< the rotation angle as typed (a number or e.g. pi/6)
    bool m_angleInRadians = false;    ///< unit of m_angleText
    std::string m_angleError;         ///< why the angle could not be used; empty if fine

    bool m_shown = true;     ///< where the panel is heading
    double m_reveal = 1.0;   ///< animation progress, 0 hidden … 1 shown (linear in time)

    float m_scrollTarget = 0.0f;           ///< where smooth scrolling is heading
    std::optional<float> m_scrollApplied;  ///< the position set last frame, to notice other scrolling
    float m_scrollbarAlpha = 0.0f;         ///< 0 hidden … 1 shown; the scrollbar appears near the cursor
};

}  // namespace gc::ui
