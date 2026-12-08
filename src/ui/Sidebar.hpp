#pragma once

/// @file Sidebar.hpp
/// @brief The left panel: the list of functions, examples and help.

#include "plot/AnimatedBasis.hpp"
#include "plot/GraphList.hpp"
#include "plot/Viewport.hpp"
#include "ui/Fonts.hpp"

#include <optional>
#include <string>

namespace gc::ui {

/// The panel where the user types functions and chooses the basis.
///
/// Each graph is shown as a card: a color dot (click — hide/show, right
/// click — change color), the input field, a delete button and a typeset
/// preview of the formula or the parse error. Pressing Enter in a field
/// adds a new empty function below and moves the cursor there.
///
/// The "Coordinate basis" section edits î and ĵ: their components can be
/// dragged or typed, presets animate to common bases, and the determinant
/// tells how the basis changes areas and orientation.
class Sidebar {
public:
    /// Width of the panel in logical points; the plot uses the rest.
    static constexpr float kWidth = 380.0f;

    /// @param pixelScale physical pixels per logical point (2 on Retina / 4K).
    Sidebar(const Fonts& fonts, float pixelScale) : m_fonts(fonts), m_pixelScale(pixelScale) {}

    /// Width of the panel in physical pixels.
    [[nodiscard]] float width() const { return px(kWidth); }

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

    Fonts m_fonts;
    float m_pixelScale;
    std::optional<plot::GraphId> m_focusRequest;
    std::optional<plot::BasisError> m_basisError;  ///< why the last edit of î or ĵ was refused

    std::string m_angleText = "30";   ///< the rotation angle as typed (a number or e.g. pi/6)
    bool m_angleInRadians = false;    ///< unit of m_angleText
    std::string m_angleError;         ///< why the angle could not be used; empty if fine
};

}  // namespace gc::ui
