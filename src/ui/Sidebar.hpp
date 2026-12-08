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
/// it (Placement).
class Sidebar {
public:
    /// Width of the panel in logical points; the plot uses the rest.
    static constexpr float kWidth = 380.0f;

    /// Gap between a floating panel and the window edges, in logical points.
    static constexpr float kIslandMargin = 10.0f;

    enum class Placement {
        Docked,    ///< full height against the left edge, opaque
        Floating,  ///< an inset rounded island; the plot shows through and around it
    };

    /// @param pixelScale physical pixels per logical point (2 on Retina / 4K).
    Sidebar(const Fonts& fonts, float pixelScale, Placement placement)
        : m_fonts(fonts), m_pixelScale(pixelScale), m_placement(placement) {}

    [[nodiscard]] Placement placement() const { return m_placement; }

    /// Where the panel is in a window of @p windowSize, in physical pixels.
    [[nodiscard]] sf::FloatRect bounds(sf::Vector2f windowSize) const;

    /// How much of the window's left side the panel takes away from the
    /// plot's focus: its width plus, when floating, the margins around it.
    [[nodiscard]] float reservedWidth() const {
        return m_placement == Placement::Floating ? px(kWidth + 2.0f * kIslandMargin) : px(kWidth);
    }

    /// Draws the panel and applies the user's edits.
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

    void drawHeader() const;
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

    void drawIslandShadow(const sf::FloatRect& island) const;

    Fonts m_fonts;
    float m_pixelScale;
    Placement m_placement;
    std::optional<plot::GraphId> m_focusRequest;
    std::optional<plot::BasisError> m_basisError;  ///< why the last edit of î or ĵ was refused

    std::string m_angleText = "30";   ///< the rotation angle as typed (a number or e.g. pi/6)
    bool m_angleInRadians = false;    ///< unit of m_angleText
    std::string m_angleError;         ///< why the angle could not be used; empty if fine
};

}  // namespace gc::ui
