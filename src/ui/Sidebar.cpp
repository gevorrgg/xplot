#include "ui/Sidebar.hpp"

#include "math/Expression.hpp"
#include "math/Formatter.hpp"
#include "plot/Palette.hpp"
#include "plot/Zoom.hpp"
#include "ui/NumberFormat.hpp"
#include "ui/Theme.hpp"

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <format>
#include <iterator>
#include <numbers>
#include <string_view>

namespace gc::ui {
namespace {

constexpr ImGuiWindowFlags kPanelFlags =
    ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

constexpr ImGuiChildFlags kCardFlags =
    ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding;

/// Width of the colored strip on the left edge of a card.
constexpr float kCardAccentWidth = 4.0f;

/// Corner radius of the floating panel, in logical points (macOS windows
/// and sidebars use about this).
constexpr float kIslandRounding = 16.0f;

/// How far left of the scrollbar (logical points) the cursor already
/// counts as "at the scrollbar", and how long it takes to fade in or out.
constexpr float kScrollbarReach = 10.0f;
// The scrollbar's distance from the content, and how far the scroll area
// reaches past the content into the panel's right padding.
constexpr float kScrollbarGap = 6.0f;
constexpr float kScrollbarOutset = 12.0f;
constexpr float kScrollbarFadeSeconds = 0.15f;

constexpr std::string_view kMathY = "\U0001D466 = ";  // "𝑦 = "

constexpr std::array<std::string_view, 8> kExamples{
    "sin(x)",   "x^2 - 2", "1/x",      "sqrt(abs(x))",
    "e^(-x^2)", "tan(x)",  "x^3 - 3x", "floor(x)",
};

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
    {"Standard", "\u00EE = (1, 0),  \u0135 = (0, 1)", {1.0, 0.0}, {0.0, 1.0}},
    {"Rotate 45\u00B0", "The whole plane turned by 45\u00B0", {kHalfSqrt2, kHalfSqrt2}, {-kHalfSqrt2, kHalfSqrt2}},
    {"Shear", "\u0135 = (1, 1): the lines x = const lean right", {1.0, 0.0}, {1.0, 1.0}},
    {"60\u00B0 lattice", "\u0135 at 60\u00B0 to \u00EE: a triangular grid", {1.0, 0.0}, {0.5, kHalfSqrt3}},
    {"Stretch", "Twice as wide, half as tall", {2.0, 0.0}, {0.0, 0.5}},
    {"Swap x \u2194 y",
     "\u00EE and \u0135 exchanged: every graph is mirrored in the line y = x,\n"
     "so y = f(x) shows the inverse function. The plane turns over about\n"
     "that line like a page. Click again to swap back.",
     {}, {}, true},
}};

struct SyntaxRow {
    const char* topic;
    const char* text;
};

constexpr std::array<SyntaxRow, 5> kSyntax{{
    {"Operators", "+   -   *   /   ^   ( )"},
    {"Functions",
     "sin cos tan cot sec csc, asin acos atan, sinh cosh tanh, exp ln log10 log2, "
     "sqrt cbrt abs sign, floor ceil round, min max"},
    {"Constants", "pi   e   tau"},
    {"Products", "2x = 2*x,  3(x+1),  (x-1)(x+1),  2pi"},
    {"Notation", "you may write \"y = …\" or \"f(x) = …\""},
}};

/// Shows @p text in a tooltip for the last item, using the regular UI font
/// whatever font is active for the item itself.
///
/// The tooltip is anchored to the item, not to the mouse: centred below it
/// (above it when there is no room below), kept inside the window, and it
/// stays put while the cursor moves over the item.
void tooltip(const Fonts& fonts, const char* text) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;

    const ImGuiStyle& style = ImGui::GetStyle();
    ImGui::PushFont(fonts.body);
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    ImGui::PopFont();
    const ImVec2 size{textSize.x + 2.0f * style.WindowPadding.x, textSize.y + 2.0f * style.WindowPadding.y};

    const ImVec2 itemMin = ImGui::GetItemRectMin();
    const ImVec2 itemMax = ImGui::GetItemRectMax();
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    const float gap = style.ItemSpacing.y;
    const float screenRight = screen->Pos.x + screen->Size.x;
    const float screenBottom = screen->Pos.y + screen->Size.y;

    float x = (itemMin.x + itemMax.x - size.x) / 2.0f;
    x = std::clamp(x, screen->Pos.x + gap, std::max(screen->Pos.x + gap, screenRight - gap - size.x));
    float y = itemMax.y + gap;
    if (y + size.y > screenBottom - gap) y = itemMin.y - gap - size.y;  // no room below: above

    // Tooltips are windows, and windows are square in this theme (the docked
    // panel must be): give them the buttons' corner radius instead.
    ImGui::SetNextWindowPos({x, y});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, style.FrameRounding);
    ImGui::BeginTooltip();
    ImGui::PushFont(fonts.body);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::EndTooltip();
    ImGui::PopStyleVar();
}

ImVec2 center(ImVec2 min, ImVec2 max) { return {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f}; }

/// Draws a minimal eye centred at @p c, @p width wide: an almond outline
/// with a small pupil when @p open; when closed, only the lower lid — a
/// shut eye. Drawn with lines, so it needs no icon font and stays sharp at
/// any scale.
void drawEye(ImDrawList* drawList, ImVec2 c, float width, bool open, ImU32 color, float thickness) {
    const float a = width / 2.0f;   // half the width
    const float h = width * 0.3f;   // half the height of the almond
    // A quadratic Bézier peaks at half its control point's offset.
    if (open) {
        drawList->PathLineTo({c.x - a, c.y});
        drawList->PathBezierQuadraticCurveTo({c.x, c.y - 2.0f * h}, {c.x + a, c.y});
        drawList->PathBezierQuadraticCurveTo({c.x, c.y + 2.0f * h}, {c.x - a, c.y});
        drawList->PathStroke(color, ImDrawFlags_Closed, thickness);
        drawList->AddCircleFilled(c, h * 0.5f, color);
    } else {
        drawList->PathLineTo({c.x - a, c.y - 0.25f * h});
        drawList->PathBezierQuadraticCurveTo({c.x, c.y + 1.5f * h}, {c.x + a, c.y - 0.25f * h});
        drawList->PathStroke(color, ImDrawFlags_None, thickness);
    }
}

/// An angle in degrees as editable text: plain digits, no exponent glyphs.
std::string formatDegrees(double degrees) {
    if (std::abs(degrees) < 1e-12) return "0";
    return std::format("{:.10g}", degrees);
}

/// An angle in radians as editable text, as a fraction of π when it is one
/// with a small denominator (π/6, −3π/4, 2π) — what people type and read.
std::string formatRadians(double radians) {
    const double turns = radians / std::numbers::pi;
    for (int denominator = 1; denominator <= 12; ++denominator) {
        const double scaled = turns * denominator;
        const double numerator = std::round(scaled);
        if (std::abs(scaled - numerator) > 1e-9 * std::max(1.0, std::abs(scaled))) continue;
        if (numerator == 0.0) return "0";
        std::string text = numerator < 0.0 ? "-" : "";
        if (std::abs(numerator) != 1.0) text += std::format("{:.0f}", std::abs(numerator));
        text += "pi";
        if (denominator > 1) text += std::format("/{}", denominator);
        return text;
    }
    return std::format("{:.10g}", radians);
}

/// Flow layout for a row of buttons: keeps the next item of @p width on the
/// current line while it fits. @p rowWidth carries the state between items.
void flowLayout(std::size_t index, float width, float& rowWidth) {
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    if (index > 0 && rowWidth + spacing + width <= ImGui::GetContentRegionAvail().x) {
        ImGui::SameLine();
        rowWidth += spacing + width;
    } else {
        rowWidth = width;
    }
}

}  // namespace

float Sidebar::revealed() const {
    const auto t = static_cast<float>(std::clamp(m_reveal, 0.0, 1.0));
    return t * t * (3.0f - 2.0f * t);  // smoothstep: eases in and out
}

void Sidebar::advanceReveal(double dtSeconds) {
    const double step = std::max(0.0, dtSeconds) / kRevealSeconds;
    m_reveal = std::clamp(m_reveal + (m_shown ? step : -step), 0.0, 1.0);
}

sf::FloatRect Sidebar::bounds(sf::Vector2f windowSize) const {
    // Slides left by its own width (plus margin and shadow when floating).
    const float hidden = 1.0f - revealed();
    if (m_placement == Placement::Docked) {
        return {{-px(kWidth) * hidden, 0.0f}, {px(kWidth), windowSize.y}};
    }
    const float margin = px(kIslandMargin);
    const float travel = px(kWidth + 2.0f * kIslandMargin + 20.0f);
    return {{margin - travel * hidden, margin}, {px(kWidth), std::max(0.0f, windowSize.y - 2.0f * margin)}};
}

sf::FloatRect Sidebar::showButtonBounds() const {
    const float margin = px(m_placement == Placement::Floating ? kIslandMargin : 8.0f);
    const float size = px(32.0f);
    return {{margin, margin}, {size, size}};
}

bool Sidebar::covers(sf::Vector2f point, sf::Vector2f windowSize) const {
    if (m_reveal > 0.0 && bounds(windowSize).contains(point)) return true;
    return !m_shown && showButtonBounds().contains(point);
}

void Sidebar::drawIslandShadow(const sf::FloatRect& island, float alpha) const {
    // A soft drop shadow: rounded rectangles growing outwards, each fainter.
    // Drawn on ImGui's background list — above the plot, below every window.
    ImDrawList* drawList = ImGui::GetBackgroundDrawList();
    constexpr int kLayers = 10;
    const float rounding = px(kIslandRounding);
    for (int layer = kLayers; layer >= 1; --layer) {
        const float spread = px(1.6f) * static_cast<float>(layer);
        const float layerAlpha = alpha * 0.022f * static_cast<float>(kLayers - layer + 1) / kLayers;
        const ImVec2 min{island.position.x - spread, island.position.y - spread + px(3.0f)};
        const ImVec2 max{island.position.x + island.size.x + spread,
                         island.position.y + island.size.y + spread + px(3.0f)};
        drawList->AddRectFilled(min, max, ImGui::GetColorU32({0.10f, 0.12f, 0.20f, layerAlpha}),
                                rounding + spread);
    }
}

bool Sidebar::sidebarToggleButton(const char* id, const char* tip) const {
    const float size = ImGui::GetFrameHeight();
    const bool clicked = ImGui::InvisibleButton(id, {size, size});
    const ImVec2 c = center(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());

    // The usual "sidebar" glyph: a window outline with a narrow left pane.
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImU32 color = ImGui::GetColorU32(palette::kTextMuted);
    const float w = px(16.0f), h = px(13.0f), thickness = px(1.25f);
    const ImVec2 min{c.x - w / 2.0f, c.y - h / 2.0f};
    const ImVec2 max{c.x + w / 2.0f, c.y + h / 2.0f};
    drawList->AddRect(min, max, color, px(3.0f), ImDrawFlags_None, thickness);
    const float divider = min.x + w * 0.36f;
    drawList->AddLine({divider, min.y}, {divider, max.y}, color, thickness);

    tooltip(m_fonts, tip);
    return clicked;
}

void Sidebar::drawShowButton() {
    // Fades in as the panel leaves; a small island of its own.
    const float alpha = 1.0f - revealed();
    if (alpha <= 0.0f) return;

    const sf::FloatRect box = showButtonBounds();
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({screen->Pos.x + box.position.x, screen->Pos.y + box.position.y});
    ImGui::SetNextWindowSize({box.size.x, box.size.y});
    if (m_placement == Placement::Floating) drawIslandShadow(box, alpha);

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, px(9.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, palette::kIslandBackground);
    ImGui::PushStyleColor(ImGuiCol_Border, palette::kIslandBorder);
    ImGui::Begin("##showSidebar", nullptr, kPanelFlags | ImGuiWindowFlags_NoScrollbar);
    // The island style is for this window only: the tooltip below is a window
    // too and must keep the usual padding, rounding and border.
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
    ImGui::SetCursorPos({(box.size.x - ImGui::GetFrameHeight()) / 2.0f, (box.size.y - ImGui::GetFrameHeight()) / 2.0f});
    const std::string tip = "Show sidebar (" + m_toggleShortcut + ")";
    if (sidebarToggleButton("##show", tip.c_str())) m_shown = true;
    ImGui::End();
    ImGui::PopStyleVar();  // alpha
}

void Sidebar::updateScrollbarVisibility() {
    // Called inside the scrolling child. Like a macOS overlay scrollbar it
    // shows only when wanted: while the cursor is over its strip (a little
    // wider than the bar, so it is easy to reach) or while it is dragged.
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 position = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const float right = position.x + size.x;
    const float zoneLeft = right - ImGui::GetStyle().ScrollbarSize - px(kScrollbarReach);
    const bool inZone = ImGui::GetScrollMaxY() > 0.0f && io.MousePos.x >= zoneLeft &&
                        io.MousePos.x <= right + px(2.0f) && io.MousePos.y >= position.y &&
                        io.MousePos.y <= position.y + size.y;
    const bool dragging =
        ImGui::GetActiveID() != 0 &&
        ImGui::GetActiveID() == ImGui::GetWindowScrollbarID(ImGui::GetCurrentWindow(), ImGuiAxis_Y);

    const float step = io.DeltaTime / kScrollbarFadeSeconds;
    m_scrollbarAlpha = std::clamp(m_scrollbarAlpha + ((inZone || dragging) ? step : -step), 0.0f, 1.0f);
}

void Sidebar::scrollSmoothly() {
    // Called inside the scrolling child, which has ImGui's own wheel
    // scrolling turned off. The wheel moves a target; the view covers
    // 1 − e^(−dt/τ) of the way to it each frame, so a notch glides instead
    // of jumping and a trackpad's stream of small deltas stays fluid.
    const ImGuiIO& io = ImGui::GetIO();
    const float current = ImGui::GetScrollY();

    // Moved by something else — the scrollbar, or keyboard focus bringing
    // a field into view: continue from there.
    if (m_scrollApplied && std::abs(current - *m_scrollApplied) > 0.5f) m_scrollTarget = current;

    if (io.MouseWheel != 0.0f && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) {
        // The same distance per notch as ImGui's own scrolling.
        m_scrollTarget -= io.MouseWheel * 5.0f * ImGui::GetFontSize();
    }
    m_scrollTarget = std::clamp(m_scrollTarget, 0.0f, ImGui::GetScrollMaxY());

    const auto t = static_cast<float>(1.0 - std::exp(-static_cast<double>(io.DeltaTime) / kScrollSeconds));
    float next = current + (m_scrollTarget - current) * t;
    if (std::abs(m_scrollTarget - next) < 0.5f) next = m_scrollTarget;
    if (next != current) ImGui::SetScrollY(next);
    m_scrollApplied = next;
}

void Sidebar::draw(plot::GraphList& graphs, plot::Viewport& viewport, plot::AnimatedBasis& basis,
                   bool& showBasisVectors, std::optional<plot::Vec2d> cursor) {
    advanceReveal(ImGui::GetIO().DeltaTime);
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    const sf::Vector2f windowSize{screen->Size.x, screen->Size.y};
    drawShowButton();
    if (m_reveal <= 0.0) return;  // fully hidden

    const sf::FloatRect panel = bounds(windowSize);
    const bool floating = m_placement == Placement::Floating;
    const float alpha = 0.25f + 0.75f * revealed();  // fades a little while sliding

    ImGui::SetNextWindowPos({screen->Pos.x + panel.position.x, screen->Pos.y + panel.position.y});
    ImGui::SetNextWindowSize({panel.size.x, panel.size.y});
    // Exactly as wide as the panel's work area: the scroll area reaches into
    // the right padding (see kScrollbarOutset), and the panel would otherwise
    // count that as overflow and scroll sideways on a horizontal swipe.
    ImGui::SetNextWindowContentSize({panel.size.x - 2.0f * ImGui::GetStyle().WindowPadding.x, 0.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    if (floating) {
        drawIslandShadow(panel, alpha);
        // Slightly translucent, like a macOS sidebar: the plot shows through.
        ImGui::PushStyleColor(ImGuiCol_WindowBg, palette::kIslandBackground);
        ImGui::PushStyleColor(ImGuiCol_Border, palette::kIslandBorder);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, px(kIslandRounding));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);  // a hairline: one physical pixel
    }
    ImGui::Begin("##sidebar", nullptr, kPanelFlags);
    if (floating) {
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
    }

    drawHeader();

    // Scrollable middle part; the footer stays pinned to the bottom.
    const ImGuiStyle& style = ImGui::GetStyle();
    const float footerHeight = ImGui::GetFrameHeight() + 2.0f * style.ItemSpacing.y + 1.0f;
    // The scrollbar is drawn inside BeginChild, in these colours: faded by
    // how visible it currently is (see updateScrollbarVisibility).
    const ImGuiCol scrollbarParts[] = {ImGuiCol_ScrollbarGrab, ImGuiCol_ScrollbarGrabHovered,
                                       ImGuiCol_ScrollbarGrabActive, ImGuiCol_ScrollbarBg};
    for (const ImGuiCol part : scrollbarParts) {
        ImVec4 color = style.Colors[part];
        color.w *= m_scrollbarAlpha;
        ImGui::PushStyleColor(part, color);
    }
    // The scroll area reaches into the panel's right padding and pads its own
    // content by kScrollbarGap on both sides (starting that much further left,
    // so the content stays aligned with the header). The scrollbar thus sits
    // near the panel edge, with a gap between it and the cards' buttons.
    const float gap = px(kScrollbarGap);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() - gap);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {gap, 0.0f});
    ImGui::BeginChild("##scroll",
                      {ImGui::GetContentRegionAvail().x + gap + px(kScrollbarOutset), -footerHeight},
                      ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(static_cast<int>(std::size(scrollbarParts)));
    updateScrollbarVisibility();
    scrollSmoothly();
    {
        PendingEdits edits;
        for (std::size_t i = 0; i < graphs.size(); ++i) {
            drawGraphCard(graphs[i], i, edits);
        }
        drawAddButton(edits);

        if (edits.removeIndex) graphs.removeAt(*edits.removeIndex);
        if (edits.addEmpty) m_focusRequest = graphs.add().id();

        ImGui::Dummy({0.0f, px(8.0f)});
        drawBasisEditor(basis, showBasisVectors);
        ImGui::Dummy({0.0f, px(8.0f)});
        drawExamples(graphs);
        ImGui::Dummy({0.0f, px(4.0f)});
        drawSyntaxHelp();
    }
    ImGui::EndChild();

    drawFooter(viewport, cursor);

    if (!floating) {
        // A hairline separating the docked panel from the plot.
        const float right = screen->Pos.x + panel.size.x - 0.5f;
        ImGui::GetWindowDrawList()->AddLine({right, screen->Pos.y},
                                            {right, screen->Pos.y + screen->Size.y},
                                            ImGui::GetColorU32(ImGuiCol_Border));
    }
    ImGui::End();
    ImGui::PopStyleVar();  // alpha
}

void Sidebar::drawHeader() {
    ImGui::PushFont(m_fonts.title);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("XPlot");
    ImGui::PopFont();

    // Hide button, at the right end of the title row.
    ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::GetFrameHeight());
    const std::string tip = "Hide sidebar (" + m_toggleShortcut + ")";
    if (sidebarToggleButton("##hide", tip.c_str())) m_shown = false;

    ImGui::PushStyleColor(ImGuiCol_Text, palette::kTextMuted);
    ImGui::TextWrapped("Type a function of x and its graph appears instantly. "
                       "Scroll to zoom, drag to pan.");
    ImGui::PopStyleColor();
    ImGui::Dummy({0.0f, px(6.0f)});
}

void Sidebar::drawGraphCard(plot::Graph& graph, std::size_t index, PendingEdits& edits) {
    ImGui::PushID(static_cast<int>(graph.id()));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {px(14.0f), px(12.0f)});
    ImGui::BeginChild("##card", {0.0f, 0.0f}, kCardFlags);
    ImGui::PopStyleVar();

    // Row: [● color] [input field] [👁 show/hide] [× delete]
    drawColorSwatch(graph);
    ImGui::SameLine();

    const float buttonSize = ImGui::GetFrameHeight();
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 2.0f * (buttonSize + spacing));
    if (m_focusRequest == graph.id()) {
        ImGui::SetKeyboardFocusHere();
        m_focusRequest.reset();
    }

    std::string text = graph.source();
    if (ImGui::InputTextWithHint("##source", "e.g. sin(x) or 2x^2 - 1", &text)) {
        graph.setSource(std::move(text));
    }
    const bool enterPressed =
        ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    if (ImGui::IsItemDeactivated() && enterPressed) edits.addEmpty = true;

    ImGui::SameLine();
    drawVisibilityToggle(graph);

    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, {0.0f, 0.0f, 0.0f, 0.0f});
    ImGui::PushStyleColor(ImGuiCol_Border, {0.0f, 0.0f, 0.0f, 0.0f});
    ImGui::PushStyleColor(ImGuiCol_Text, palette::kTextMuted);
    if (ImGui::Button("×##delete", {buttonSize, buttonSize})) edits.removeIndex = index;
    ImGui::PopStyleColor(3);

    drawFormulaPreview(graph);
    drawCardAccent(graph);

    ImGui::EndChild();
    ImGui::PopID();
}

void Sidebar::drawCardAccent(const plot::Graph& graph) const {
    // Drawn from inside the card: ImGui renders child windows on top of
    // their parent, so a strip drawn by the parent would be hidden.
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 max{min.x + px(kCardAccentWidth), min.y + ImGui::GetWindowSize().y};

    // Clipped to the strip and to the list the card is in: the card's own
    // clip rectangle excludes its padding, where the strip is, but a card
    // scrolled partly out of the list must not draw it over the header.
    ImVec2 clipMin = min;
    ImVec2 clipMax = max;
    if (const ImGuiWindow* list = ImGui::GetCurrentWindow()->ParentWindow) {
        clipMin = ImMax(clipMin, list->InnerClipRect.Min);
        clipMax = ImMin(clipMax, list->InnerClipRect.Max);
    }
    if (clipMin.x >= clipMax.x || clipMin.y >= clipMax.y) return;  // scrolled out entirely

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->PushClipRect(clipMin, clipMax, false);
    drawList->AddRectFilled(min, max, toImU32(graph.color(), graph.isVisible() ? 1.0f : 0.3f),
                            ImGui::GetStyle().ChildRounding, ImDrawFlags_RoundCornersLeft);
    drawList->PopClipRect();
}

void Sidebar::drawVisibilityToggle(plot::Graph& graph) const {
    const float size = ImGui::GetFrameHeight();
    if (ImGui::InvisibleButton("##visibility", {size, size})) graph.setVisible(!graph.isVisible());

    // No button frame and no hover effect: just the eye.
    const ImVec4 color = graph.isVisible() ? palette::kTextMuted : palette::kTextFaint;
    drawEye(ImGui::GetWindowDrawList(), center(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()),
            px(13.0f), graph.isVisible(), ImGui::GetColorU32(color), px(1.25f));
}

void Sidebar::drawColorSwatch(plot::Graph& graph) const {
    const float size = ImGui::GetFrameHeight();
    ImGui::InvisibleButton("##swatch", {size, size},
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left) || ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        ImGui::OpenPopup("##color");
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 c = center(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    if (ImGui::IsItemHovered()) drawList->AddCircleFilled(c, size / 2.0f, toImU32(graph.color(), 0.15f));
    if (graph.isVisible()) {
        drawList->AddCircleFilled(c, px(8.0f), toImU32(graph.color()));
    } else {
        drawList->AddCircle(c, px(7.5f), toImU32(graph.color()), 0, px(2.0f));
    }


    if (ImGui::BeginPopup("##color")) {
        ImGui::TextDisabled("Graph color");

        constexpr std::size_t kPerRow = 4;
        for (std::size_t i = 0; i < plot::kGraphColors.size(); ++i) {
            if (i % kPerRow != 0) ImGui::SameLine();
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::ColorButton("##preset", toImVec4(plot::kGraphColors[i]),
                                   ImGuiColorEditFlags_NoTooltip, {px(32.0f), px(32.0f)})) {
                graph.setColor(plot::kGraphColors[i]);
            }
            ImGui::PopID();
        }

        ImGui::Spacing();
        ImVec4 color = toImVec4(graph.color());
        ImGui::SetNextItemWidth(4.0f * px(32.0f) + 3.0f * ImGui::GetStyle().ItemSpacing.x);
        if (ImGui::ColorPicker3("##picker", &color.x,
                                ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoInputs |
                                    ImGuiColorEditFlags_PickerHueWheel)) {
            graph.setColor(toSfColor(color));
        }
        ImGui::EndPopup();
    }
}

void Sidebar::drawFormulaPreview(const plot::Graph& graph) const {
    if (graph.isBlank()) return;

    const float indent = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;
    ImGui::Indent(indent);

    if (!graph.error().empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, palette::kError);
        ImGui::TextWrapped("%s", graph.error().c_str());
        ImGui::PopStyleColor();
    } else {
        const std::string formula = std::string(kMathY) + graph.prettyText();
        ImGui::PushFont(m_fonts.math);
        ImGui::PushStyleColor(ImGuiCol_Text, graph.isVisible() ? palette::kText : palette::kTextMuted);
        ImGui::TextWrapped("%s", formula.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }

    ImGui::Unindent(indent);
}

void Sidebar::drawAddButton(PendingEdits& edits) const {
    ImGui::PushFont(m_fonts.bold);
    ImGui::PushStyleColor(ImGuiCol_Text, palette::kAccent);
    if (ImGui::Button("+   Add function", {-FLT_MIN, 0.0f})) edits.addEmpty = true;
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void Sidebar::drawExamples(plot::GraphList& graphs) const {
    ImGui::PushFont(m_fonts.bold);
    ImGui::TextUnformatted("Examples");
    ImGui::PopFont();

    ImGui::PushFont(m_fonts.mathSmall);
    float rowWidth = 0.0f;

    for (std::size_t i = 0; i < kExamples.size(); ++i) {
        const std::string label = math::toPrettyMath(kExamples[i]);
        flowLayout(i, ImGui::CalcTextSize(label.c_str()).x + 2.0f * ImGui::GetStyle().FramePadding.x,
                   rowWidth);

        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Button(label.c_str())) graphs.add(std::string(kExamples[i]));
        ImGui::PopID();
    }
    ImGui::PopFont();
}

void Sidebar::drawBasisEditor(plot::AnimatedBasis& basis, bool& showBasisVectors) {
    ImGui::PushFont(m_fonts.bold);
    const bool open = ImGui::CollapsingHeader("Coordinate basis", ImGuiTreeNodeFlags_DefaultOpen);
    ImGui::PopFont();
    if (!open) return;

    drawBasisVectorInput(basis, plot::BasisVector::I);
    drawBasisVectorInput(basis, plot::BasisVector::J);

    // det B is the factor by which the basis scales areas; its sign tells
    // whether the plane keeps its orientation or appears mirrored.
    const double det = basis.target().determinant();
    ImGui::PushStyleColor(ImGuiCol_Text, palette::kTextMuted);
    ImGui::TextWrapped("det = %s:  areas \u00D7%s, %s", formatNumber(det).c_str(),
                       formatNumber(std::abs(det)).c_str(),
                       det > 0.0 ? "orientation kept" : "mirrored");
    ImGui::PopStyleColor();

    if (m_basisError) {
        ImGui::PushStyleColor(ImGuiCol_Text, palette::kError);
        ImGui::TextWrapped("%s", plot::describe(*m_basisError).data());
        ImGui::PopStyleColor();
    }

    drawBasisPresets(basis);
    drawRotation(basis);

    ImGui::Checkbox("Show \u00EE and \u0135 on the plot", &showBasisVectors);
    tooltip(m_fonts, "Drag the arrow tips to change the basis.\n"
                     "Near round values they click into place; hold Shift to move them freely.");
}

void Sidebar::drawRotation(plot::AnimatedBasis& basis) {
    // Row: [Rotate] [angle ..........] [° | rad]
    const ImGuiStyle& style = ImGui::GetStyle();
    bool apply = ImGui::Button("Rotate");
    tooltip(m_fonts, "Turn the whole plane by this angle:\n"
                     "counter-clockwise if positive, clockwise if negative.\n"
                     "Accepts expressions such as pi/6 or -45.");

    const auto unitWidth = [&](const char* label) {
        return ImGui::CalcTextSize(label).x + 2.0f * style.FramePadding.x;
    };
    const float unitsWidth = unitWidth("\u00B0") + unitWidth("rad");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - unitsWidth - style.ItemSpacing.x);
    if (ImGui::InputTextWithHint("##angle", m_angleInRadians ? "e.g. pi/4" : "e.g. 45", &m_angleText,
                                 ImGuiInputTextFlags_EnterReturnsTrue)) {
        apply = true;
    }
    if (ImGui::IsItemEdited()) m_angleError.clear();

    // Unit switch: two joined buttons, the active one highlighted.
    ImGui::SameLine(0.0f, style.ItemSpacing.x);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.0f, style.ItemSpacing.y});
    for (const bool radians : {false, true}) {
        if (radians) ImGui::SameLine();
        const bool active = m_angleInRadians == radians;
        ImGui::PushStyleColor(ImGuiCol_Button, active ? style.Colors[ImGuiCol_ButtonActive]
                                                      : style.Colors[ImGuiCol_Button]);
        ImGui::PushStyleColor(ImGuiCol_Text, active ? palette::kText : palette::kTextMuted);
        if (ImGui::Button(radians ? "rad" : "\u00B0")) setAngleUnit(radians);
        ImGui::PopStyleColor(2);
    }
    ImGui::PopStyleVar();

    if (apply) {
        if (const auto value = math::evaluateConstant(m_angleText)) {
            basis.rotateBy(m_angleInRadians ? *value : *value * std::numbers::pi / 180.0);
            m_angleError.clear();
        } else {
            m_angleError = value.error();
        }
    }
    if (!m_angleError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, palette::kError);
        ImGui::TextWrapped("%s", m_angleError.c_str());
        ImGui::PopStyleColor();
    }
}

void Sidebar::setAngleUnit(bool radians) {
    if (radians == m_angleInRadians) return;
    // Keep the angle, change its unit: 30° becomes pi/6. Text that is not
    // a number yet is left as typed.
    if (const auto value = math::evaluateConstant(m_angleText)) {
        m_angleText = radians ? formatRadians(*value * std::numbers::pi / 180.0)
                              : formatDegrees(*value * 180.0 / std::numbers::pi);
        m_angleError.clear();
    }
    m_angleInRadians = radians;
}

void Sidebar::drawBasisVectorInput(plot::AnimatedBasis& basis, plot::BasisVector which) {
    const bool isI = which == plot::BasisVector::I;
    ImGui::PushID(isI ? "i" : "j");

    ImGui::AlignTextToFramePadding();
    ImGui::PushFont(m_fonts.bold);
    ImGui::PushStyleColor(ImGuiCol_Text, toImVec4(isI ? plot::canvas::kBasisI : plot::canvas::kBasisJ));
    ImGui::TextUnformatted(isI ? "\u00EE" : "\u0135");
    ImGui::PopStyleColor();
    ImGui::PopFont();

    ImGui::SameLine(0.0f, px(10.0f));
    ImGui::SetNextItemWidth(-FLT_MIN);

    // Shows where the basis is heading, so an animation in progress does
    // not make the numbers flicker.
    const plot::Vec2d vector = basis.target().vector(which);
    std::array<double, 2> components{vector.x, vector.y};
    // Plain text fields: one click to edit. The value is applied as you
    // type; while the text is not a number ImGui keeps the old value.
    if (ImGui::InputScalarN("##components", ImGuiDataType_Double, components.data(), 2, nullptr,
                            nullptr, "%.6g", ImGuiInputTextFlags_CharsScientific)) {
        // An edit that would make the vectors parallel (or zero) is refused,
        // so the plot always shows a valid basis.
        if (const auto edited = basis.target().with(which, {components[0], components[1]})) {
            basis.set(*edited);
            m_basisError.reset();
        } else {
            m_basisError = edited.error();
        }
    }
    // Leaving the field shows the last valid value again, so the
    // explanation of a refused value is no longer needed.
    if (ImGui::IsItemDeactivated()) m_basisError.reset();
    ImGui::PopID();
}

void Sidebar::drawBasisPresets(plot::AnimatedBasis& basis) {
    float rowWidth = 0.0f;
    for (std::size_t i = 0; i < kBasisPresets.size(); ++i) {
        const BasisPreset& preset = kBasisPresets[i];
        flowLayout(i, ImGui::CalcTextSize(preset.name).x + 2.0f * ImGui::GetStyle().FramePadding.x,
                   rowWidth);

        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Button(preset.name)) {
            if (preset.swapsCurrent) {
                // From where the plane is heading, so that two quick clicks
                // also cancel out mid-animation.
                basis.animateTo(basis.target().swapped());
                m_basisError.reset();
            } else if (const auto target = plot::Basis::make(preset.i, preset.j)) {
                // The fixed presets are valid bases by construction.
                basis.animateTo(*target);
                m_basisError.reset();
            }
        }
        ImGui::PopID();
        tooltip(m_fonts, preset.hint);
    }
}

void Sidebar::drawSyntaxHelp() const {
    ImGui::PushFont(m_fonts.bold);
    const bool open = ImGui::CollapsingHeader("Syntax reference");
    ImGui::PopFont();
    if (!open) return;

    if (ImGui::BeginTable("##syntax", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableSetupColumn("topic", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("text", ImGuiTableColumnFlags_WidthStretch);
        for (const SyntaxRow& row : kSyntax) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", row.topic);
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", row.text);
        }
        ImGui::EndTable();
    }
}

void Sidebar::drawFooter(plot::Viewport& viewport, std::optional<plot::Vec2d> cursor) const {
    ImGui::Separator();
    if (ImGui::Button("Reset")) viewport.reset();
    tooltip(m_fonts, "Back to the origin (Home key)");

    // Zoom buttons: an alternative to the mouse wheel, zooming around the
    // centre of the plot.
    const float buttonSize = ImGui::GetFrameHeight();
    const sf::Vector2f plotCenter = viewport.focusCenter();
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);  // keep zooming while held
    ImGui::SameLine();
    if (ImGui::Button("\u2212##zoomOut", {buttonSize, buttonSize})) {
        viewport.zoom(plotCenter, plot::zoom::factor(-plot::zoom::kPerStep));
    }
    tooltip(m_fonts, "Zoom out (\u2212 key)");
    ImGui::SameLine();
    if (ImGui::Button("+##zoomIn", {buttonSize, buttonSize})) {
        viewport.zoom(plotCenter, plot::zoom::factor(plot::zoom::kPerStep));
    }
    tooltip(m_fonts, "Zoom in (+ key)");
    ImGui::PopItemFlag();

    if (cursor) {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("x = %s   y = %s", formatNumber(cursor->x).c_str(),
                            formatNumber(cursor->y).c_str());
    }
}

}  // namespace gc::ui
