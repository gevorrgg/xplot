#include "ui/sidebar/BasisEditor.hpp"

#include "math/Expression.hpp"
#include "math/NumberFormat.hpp"
#include "plot/Palette.hpp"
#include "ui/AngleFormat.hpp"
#include "ui/Theme.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <array>
#include <cmath>
#include <format>
#include <numbers>

namespace gc::ui {
namespace {

/// A named basis the user can switch to with one click.
struct BasisPreset {
    const char* name;
    const char* hint;
    plot::Vec2d i;
    plot::Vec2d j;
    /// Instead of jumping to (i, j), exchange the current î and ĵ: a
    /// second click undoes the first.
    bool swapsCurrent = false;
};

constexpr double kHalfSqrt2 = 0.70710678118654752;  // cos 45° = sin 45°
constexpr double kHalfSqrt3 = 0.86602540378443865;  // sin 60°

constexpr std::array<BasisPreset, 6> kBasisPresets{{
    {"Standard", "î = (1, 0),  ĵ = (0, 1)", {1.0, 0.0}, {0.0, 1.0}},
    {"Rotate 45°", "The whole plane turned by 45°", {kHalfSqrt2, kHalfSqrt2}, {-kHalfSqrt2, kHalfSqrt2}},
    {"Shear", "ĵ = (1, 1): the lines x = const lean right", {1.0, 0.0}, {1.0, 1.0}},
    {"60° lattice", "ĵ at 60° to î: a triangular grid", {1.0, 0.0}, {0.5, kHalfSqrt3}},
    {"Stretch", "Twice as wide, half as tall", {2.0, 0.0}, {0.0, 0.5}},
    {"Swap x ↔ y",
     "î and ĵ exchanged: every graph is mirrored in the line y = x,\n"
     "so y = f(x) shows the inverse function. The plane turns over about\n"
     "that line like a page. Click again to swap back.",
     {}, {}, true},
}};

constexpr std::string_view kDegrees = "°";
constexpr std::string_view kRadians = "rad";

}  // namespace

void BasisEditor::draw(plot::AnimatedBasis& basis, bool& showBasisVectors) {
    if (!Section("Coordinate basis").openByDefault()) return;

    drawVectorInput(basis, plot::BasisVector::I);
    drawVectorInput(basis, plot::BasisVector::J);

    // det B is the factor by which the basis scales areas; its sign tells
    // whether the plane keeps its orientation or appears mirrored.
    const double determinant = basis.target().determinant();
    Text(std::format("det = {}:  areas ×{}, {}", math::formatNumber(determinant),
                     math::formatNumber(std::abs(determinant)),
                     determinant > 0.0 ? "orientation kept" : "mirrored"))
        .muted()
        .wrapped();
    if (m_basisError) Text(plot::describe(*m_basisError)).error().wrapped();

    drawPresets(basis);
    drawRotation(basis);

    Checkbox("Show î and ĵ on the plot", showBasisVectors)
        .tooltip("Drag the arrow tips to change the basis.\n"
                 "Near round values they click into place; hold Shift to move them freely.");
}

void BasisEditor::drawVectorInput(plot::AnimatedBasis& basis, plot::BasisVector basis_vector) {
    // Row: [î] [x component] [y component]
    const bool is_vector_i = basis_vector == plot::BasisVector::I;
    const IdScope id(is_vector_i ? "i" : "j");

    Text(is_vector_i ? "î" : "ĵ")
        .bold()
        .color(toImVec4(is_vector_i ? plot::canvasTheme(colors().is_dark).basisI
                                    : plot::canvasTheme(colors().is_dark).basisJ))
        .alignedToFrame();
    ImGui::SameLine(0.0f, to_pixels(10.0f));

    // Shows where the basis is heading, so an animation in progress does
    // not make the numbers flicker. The value is applied as you type.
    const plot::Vec2d vector = basis.target().vector(basis_vector);
    std::array<double, 2> components{vector.x, vector.y};
    const InputState input = NumberFields("components", components).fillWidth();
    if (input.was_changed) {
        // An edit that would make the vectors parallel (or zero) is refused,
        // so the plot always shows a valid basis.
        if (const auto edited_basis =
                basis.target().with_vector(basis_vector, {components[0], components[1]})) {
            basis.jump_to(*edited_basis);
            m_basisError.reset();
        } else {
            m_basisError = edited_basis.error();
        }
    }
    // Leaving the field shows the last valid value again, so the
    // explanation of a refused value is no longer needed.
    if (input.was_deactivated) m_basisError.reset();
}

void BasisEditor::drawPresets(plot::AnimatedBasis& basis) {
    FlowRow row;
    for (const BasisPreset& preset : kBasisPresets) {
        row.place_next_button(preset.name);
        if (!Button(preset.name).tooltip(preset.hint)) continue;

        if (preset.swapsCurrent) {
            // From where the plane is heading, so that two quick clicks also
            // cancel out mid-animation.
            basis.animateTo(basis.target().swapped());
        } else if (const auto preset_basis = plot::Basis::make(preset.i, preset.j)) {
            // The fixed presets are valid bases by construction.
            basis.animateTo(*preset_basis);
        }
        m_basisError.reset();
    }
}

void BasisEditor::drawRotation(plot::AnimatedBasis& basis) {
    // Row: [Rotate] [angle ..........] [° | rad]
    const ImGuiStyle& style = ImGui::GetStyle();
    bool should_rotate = false;
    if (Button("Rotate").tooltip("Turn the whole plane by this angle:\n"
                                 "counter-clockwise if positive, clockwise if negative.\n"
                                 "Accepts expressions such as pi/6 or -45.")) {
        should_rotate = true;
    }

    ImGui::SameLine();
    const float unitsWidth = Segmented::width({kDegrees, kRadians});
    const InputState angle_input =
        TextInput("angle", m_angleText)
            .hint(m_angleInRadians ? "e.g. pi/4" : "e.g. 45")
            .widthPixels(ImGui::GetContentRegionAvail().x - unitsWidth - style.ItemSpacing.x);
    if (angle_input.was_submitted) should_rotate = true;
    if (angle_input.was_changed) m_angleError.clear();

    ImGui::SameLine(0.0f, style.ItemSpacing.x);
    int unit_index = m_angleInRadians ? 1 : 0;
    if (Segmented("unit", {kDegrees, kRadians}, unit_index)) setAngleUnit(unit_index == 1);

    if (should_rotate) {
        if (const auto entered_angle = math::evaluateConstant(m_angleText)) {
            basis.rotateBy(m_angleInRadians ? *entered_angle
                                            : *entered_angle * std::numbers::pi / 180.0);
            m_angleError.clear();
        } else {
            m_angleError = entered_angle.error();
        }
    }
    if (!m_angleError.empty()) Text(m_angleError).error().wrapped();
}

void BasisEditor::setAngleUnit(bool use_radians) {
    if (use_radians == m_angleInRadians) return;
    // Keep the angle, change its unit: 30° becomes pi/6. Text that is not
    // a number yet is left as typed.
    if (const auto entered_angle = math::evaluateConstant(m_angleText)) {
        m_angleText = use_radians ? formatRadians(*entered_angle * std::numbers::pi / 180.0)
                                  : formatDegrees(*entered_angle * 180.0 / std::numbers::pi);
        m_angleError.clear();
    }
    m_angleInRadians = use_radians;
}

}  // namespace gc::ui
