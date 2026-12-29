#include "ui/widgets/Widgets.hpp"

#include "ui/Theme.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Style.hpp"

#include <imgui_stdlib.h>

#include <algorithm>
#include <cfloat>
#include <utility>

namespace gc::ui {
namespace {

constexpr ImVec4 kTransparent{0.0f, 0.0f, 0.0f, 0.0f};

/// "label##id": ImGui shows the part before ## and identifies by the whole.
std::string labelWithId(std::string_view label, std::string_view id) {
    std::string text(label);
    if (!id.empty()) {
        text += "##";
        text += id;
    }
    return text;
}

ImVec2 itemCenter() {
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    return {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
}

bool enterPressed() {
    return ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
}

}  // namespace

std::string wrapAtSpaces(std::string text, float width) {
    std::size_t lineStart = 0;
    std::optional<std::size_t> lastSpace;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        if (i < text.size() && text[i] == '\n') {
            lineStart = i + 1;
            lastSpace.reset();
            continue;
        }
        if (i < text.size() && text[i] != ' ') continue;

        // A word ends at i: does the line still fit with it?
        const float lineWidth = ImGui::CalcTextSize(text.data() + lineStart, text.data() + i).x;
        if (lineWidth > width && lastSpace) {
            text[*lastSpace] = '\n';
            lineStart = *lastSpace + 1;
        }
        lastSpace = i < text.size() ? std::optional(i) : std::nullopt;
    }
    return text;
}

void tooltip(std::string_view text) {
    if (text.empty() || !ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;

    const ImGuiStyle& style = ImGui::GetStyle();
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    ImGui::PushFont(fonts().body);
    const ImVec2 textSize = ImGui::CalcTextSize(begin, end);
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
    const Style rounded = Style().var(ImGuiStyleVar_WindowRounding, style.FrameRounding);
    ImGui::BeginTooltip();
    {
        const Style body = Style().font(fonts().body);
        ImGui::TextUnformatted(begin, end);
    }
    ImGui::EndTooltip();
}

void verticalSpace(float points) {
    ImGui::Dummy({0.0f, to_pixels(points)});
}

// --- Text --------------------------------------------------------------------

Text::~Text() {
    Style style;
    if (m_font != nullptr) style.font(m_font);
    if (m_color) style.text(*m_color);
    if (m_alignedToFrame) ImGui::AlignTextToFramePadding();

    const std::string text = m_wrapped ? wrapAtSpaces(m_text, ImGui::GetContentRegionAvail().x) : m_text;
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

Text&& Text::color(const ImVec4& color) && {
    m_color = color;
    return std::move(*this);
}
Text&& Text::muted() && { return std::move(*this).color(colors().textMuted); }
Text&& Text::faint() && { return std::move(*this).color(colors().textFaint); }
Text&& Text::error() && { return std::move(*this).color(colors().error); }

Text&& Text::font(ImFont* font) && {
    m_font = font;
    return std::move(*this);
}
Text&& Text::bold() && { return std::move(*this).font(fonts().bold); }
Text&& Text::title() && { return std::move(*this).font(fonts().title); }
Text&& Text::math() && { return std::move(*this).font(fonts().math); }

Text&& Text::wrapped() && {
    m_wrapped = true;
    return std::move(*this);
}

Text&& Text::alignedToFrame() && {
    m_alignedToFrame = true;
    return std::move(*this);
}

// --- Button ------------------------------------------------------------------

Button::~Button() {
    if (!m_drawn) draw();
}

Button&& Button::id(std::string_view id) && {
    m_id = id;
    return std::move(*this);
}

Button&& Button::size(ImVec2 pixels) && {
    m_size = pixels;
    return std::move(*this);
}

Button&& Button::square() && {
    m_square = true;
    return std::move(*this);
}

Button&& Button::fullWidth() && {
    m_size = {-FLT_MIN, 0.0f};
    return std::move(*this);
}

Button&& Button::ghost() && {
    m_ghost = true;
    return std::move(*this);
}

Button&& Button::selected(bool selected) && {
    m_selected = selected;
    return std::move(*this);
}

Button&& Button::textColor(const ImVec4& color) && {
    m_textColor = color;
    return std::move(*this);
}

Button&& Button::font(ImFont* font) && {
    m_font = font;
    return std::move(*this);
}

Button&& Button::repeat() && {
    m_repeat = true;
    return std::move(*this);
}

Button&& Button::tooltip(std::string_view text) && {
    m_tooltip = text;
    return std::move(*this);
}

Button::operator bool() && { return draw(); }

bool Button::draw() {
    m_drawn = true;
    bool clicked = false;
    {
        Style style;
        if (m_font != nullptr) style.font(m_font);
        if (m_ghost) style.color(ImGuiCol_Button, kTransparent).color(ImGuiCol_Border, kTransparent);
        if (m_selected) style.color(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        if (m_textColor) style.text(*m_textColor);

        const float frame = ImGui::GetFrameHeight();
        const ImVec2 size = m_square ? ImVec2{frame, frame} : m_size;
        if (m_repeat) ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
        clicked = ImGui::Button(labelWithId(m_label, m_id).c_str(), size);
        if (m_repeat) ImGui::PopItemFlag();
    }
    ui::tooltip(m_tooltip);  // in the regular style, not the button's
    return clicked;
}

// --- IconButton --------------------------------------------------------------

IconButton::~IconButton() {
    if (!m_drawn) draw();
}

IconButton&& IconButton::color(const ImVec4& color) && {
    m_color = color;
    return std::move(*this);
}

IconButton&& IconButton::tooltip(std::string_view text) && {
    m_tooltip = text;
    return std::move(*this);
}

IconButton::operator bool() && { return draw(); }

bool IconButton::draw() {
    m_drawn = true;
    const float size = ImGui::GetFrameHeight();
    const bool clicked = ImGui::InvisibleButton(labelWithId("", m_id).c_str(), {size, size});
    drawIcon(ImGui::GetWindowDrawList(), m_icon, itemCenter(),
             ImGui::GetColorU32(m_color.value_or(colors().textMuted)));
    ui::tooltip(m_tooltip);
    return clicked;
}

// --- Segmented ---------------------------------------------------------------

Segmented::~Segmented() {
    if (!m_drawn) draw();
}

float Segmented::width(std::initializer_list<std::string_view> labels) {
    float total = 0.0f;
    for (const std::string_view label : labels) {
        total += ImGui::CalcTextSize(label.data(), label.data() + label.size()).x +
                 2.0f * ImGui::GetStyle().FramePadding.x;
    }
    return total;
}

Segmented::operator bool() && { return draw(); }

bool Segmented::draw() {
    m_drawn = true;
    const IdScope id(m_id);
    // Joined: no gap between the buttons.
    const float rowSpacing = ImGui::GetStyle().ItemSpacing.y;
    const Style joined = Style().var(ImGuiStyleVar_ItemSpacing, ImVec2{0.0f, rowSpacing});

    bool changed = false;
    for (std::size_t i = 0; i < m_labels.size(); ++i) {
        if (i > 0) ImGui::SameLine();
        const bool chosen = static_cast<int>(i) == m_selected;
        if (Button(m_labels[i]).selected(chosen).textColor(chosen ? colors().text : colors().textMuted) &&
            !chosen) {
            m_selected = static_cast<int>(i);
            changed = true;
        }
    }
    return changed;
}

// --- Checkbox ----------------------------------------------------------------

Checkbox::~Checkbox() {
    if (!m_drawn) draw();
}

Checkbox&& Checkbox::tooltip(std::string_view text) && {
    m_tooltip = text;
    return std::move(*this);
}

Checkbox::operator bool() && { return draw(); }

bool Checkbox::draw() {
    m_drawn = true;
    const bool toggled = ImGui::Checkbox(m_label.c_str(), &m_value);
    ui::tooltip(m_tooltip);
    return toggled;
}

// --- TextInput ---------------------------------------------------------------

TextInput::~TextInput() {
    if (!m_drawn) draw();
}

TextInput&& TextInput::hint(std::string_view hint) && {
    m_hint = hint;
    return std::move(*this);
}

TextInput&& TextInput::widthPixels(float width) && {
    m_width = width;
    return std::move(*this);
}

TextInput&& TextInput::focus(bool focus) && {
    m_focus = focus;
    return std::move(*this);
}

TextInput::operator InputState() && { return draw(); }

InputState TextInput::draw() {
    m_drawn = true;
    if (m_width) ImGui::SetNextItemWidth(*m_width);
    if (m_focus) ImGui::SetKeyboardFocusHere();

    const std::string label = labelWithId("", m_id);
    InputState state;
    state.was_changed = m_hint.empty()
                            ? ImGui::InputText(label.c_str(), &m_text)
                            : ImGui::InputTextWithHint(label.c_str(), m_hint.c_str(), &m_text);
    state.was_deactivated = ImGui::IsItemDeactivated();
    state.was_submitted = state.was_deactivated && enterPressed();
    return state;
}

// --- NumberFields ------------------------------------------------------------

NumberFields::~NumberFields() {
    if (!m_drawn) draw();
}

NumberFields&& NumberFields::fillWidth() && {
    m_width = -FLT_MIN;
    return std::move(*this);
}

NumberFields&& NumberFields::widthPixels(float width) && {
    m_width = width;
    return std::move(*this);
}

NumberFields::operator InputState() && { return draw(); }

InputState NumberFields::draw() {
    m_drawn = true;
    if (m_width) ImGui::SetNextItemWidth(*m_width);

    // Plain text fields: one click to edit. While the text is not a number
    // ImGui keeps the old value.
    InputState state;
    state.was_changed =
        ImGui::InputScalarN(labelWithId("", m_id).c_str(), ImGuiDataType_Double, m_values.data(),
                            static_cast<int>(m_values.size()), nullptr, nullptr, "%.6g",
                            ImGuiInputTextFlags_CharsScientific);
    state.was_deactivated = ImGui::IsItemDeactivated();
    state.was_submitted = state.was_deactivated && enterPressed();
    return state;
}

// --- Slider ------------------------------------------------------------------

Slider::~Slider() {
    if (!m_drawn) draw();
}

Slider&& Slider::widthPixels(float width) && {
    m_width = width;
    return std::move(*this);
}

Slider::operator bool() && { return draw(); }

bool Slider::draw() {
    m_drawn = true;
    if (m_width) ImGui::SetNextItemWidth(*m_width);

    // ImGui handles the input; the look is drawn here: a thin rail, filled
    // up to the value, and a round knob. ImGui's own frame and grab are
    // made invisible, but the grab keeps the knob's width so that values
    // map to the same positions.
    const float knob = to_pixels(14.0f);
    const float grabPadding = 2.0f;  // ImGui's fixed inset of the grab
    bool changed = false;
    {
        const Style style = Style()
                                .var(ImGuiStyleVar_GrabMinSize, knob)
                                .var(ImGuiStyleVar_FrameBorderSize, 0.0f)
                                .color(ImGuiCol_FrameBg, kTransparent)
                                .color(ImGuiCol_FrameBgHovered, kTransparent)
                                .color(ImGuiCol_FrameBgActive, kTransparent)
                                .color(ImGuiCol_SliderGrab, kTransparent)
                                .color(ImGuiCol_SliderGrabActive, kTransparent);
        changed = ImGui::SliderScalar(labelWithId("", m_id).c_str(), ImGuiDataType_Double, &m_value, &m_min,
                                      &m_max, "", ImGuiSliderFlags_NoRoundToFormat);
    }

    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const float y = (min.y + max.y) / 2.0f;
    const float left = min.x + grabPadding + knob / 2.0f;
    const float right = max.x - grabPadding - knob / 2.0f;
    const double span = m_max - m_min;
    const auto fraction = static_cast<float>(span > 0.0 ? std::clamp((m_value - m_min) / span, 0.0, 1.0) : 0.0);
    const float x = left + (right - left) * fraction;

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float rail = to_pixels(4.0f);
    drawList->AddRectFilled({left, y - rail / 2.0f}, {right, y + rail / 2.0f}, ImGui::GetColorU32(ImGuiCol_Border),
                            rail / 2.0f);
    drawList->AddRectFilled({left, y - rail / 2.0f}, {x, y + rail / 2.0f},
                            ImGui::GetColorU32(ImGuiCol_SliderGrab, 0.6f), rail / 2.0f);

    const bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive();
    drawList->AddCircleFilled({x, y}, knob / 2.0f + (hot ? to_pixels(1.0f) : 0.0f),
                              ImGui::GetColorU32(ImGuiCol_SliderGrab));
    drawList->AddCircleFilled({x, y}, knob / 2.0f - to_pixels(3.0f), IM_COL32(255, 255, 255, 255));
    return changed;
}

// --- Section -----------------------------------------------------------------

Section::~Section() {
    if (!m_drawn) draw();
}

Section&& Section::openByDefault() && {
    m_openByDefault = true;
    return std::move(*this);
}

Section::operator bool() && { return draw(); }

bool Section::draw() {
    m_drawn = true;
    const Style bold = Style().font(fonts().bold);
    return ImGui::CollapsingHeader(m_title.c_str(), m_openByDefault ? ImGuiTreeNodeFlags_DefaultOpen : 0);
}

// --- FlowRow -----------------------------------------------------------------

void FlowRow::next(float width) {
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    if (!m_first && m_rowWidth + spacing + width <= ImGui::GetContentRegionAvail().x) {
        ImGui::SameLine();
        m_rowWidth += spacing + width;
    } else {
        m_rowWidth = width;
    }
    m_first = false;
}

void FlowRow::nextButton(std::string_view label) {
    const float textWidth = ImGui::CalcTextSize(label.data(), label.data() + label.size(), true).x;
    next(textWidth + 2.0f * ImGui::GetStyle().FramePadding.x);
}

}  // namespace gc::ui
