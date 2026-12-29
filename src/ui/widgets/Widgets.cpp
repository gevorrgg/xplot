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

constexpr ImVec4 transparent{0.0f, 0.0f, 0.0f, 0.0f};

std::string label_with_id(std::string_view label, std::string_view id);
ImVec2 find_item_center();
bool is_enter_pressed();

}  // namespace

void tooltip(std::string_view text) {
    if (text.empty() || !ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;

    const ImGuiStyle& style = ImGui::GetStyle();
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    ImGui::PushFont(ui::fonts().body);
    const ImVec2 text_size = ImGui::CalcTextSize(begin, end);
    ImGui::PopFont();
    const ImVec2 size{text_size.x + 2.0f * style.WindowPadding.x,
                      text_size.y + 2.0f * style.WindowPadding.y};

    const ImVec2 item_min = ImGui::GetItemRectMin();
    const ImVec2 item_max = ImGui::GetItemRectMax();
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    const float gap = style.ItemSpacing.y;
    const float screen_right = screen->Pos.x + screen->Size.x;
    const float screen_bottom = screen->Pos.y + screen->Size.y;

    float x = (item_min.x + item_max.x - size.x) / 2.0f;
    x = std::clamp(x, screen->Pos.x + gap,
                   std::max(screen->Pos.x + gap, screen_right - gap - size.x));
    float y = item_max.y + gap;
    if (y + size.y > screen_bottom - gap) y = item_min.y - gap - size.y;  // no room below: above

    // Tooltips are windows, and windows are square in this theme (the docked
    // panel must be): give them the buttons' corner radius instead.
    ImGui::SetNextWindowPos({x, y});
    const Style rounded = Style().style_variable(ImGuiStyleVar_WindowRounding, style.FrameRounding);
    ImGui::BeginTooltip();
    {
        const Style body = Style().font(ui::fonts().body);
        ImGui::TextUnformatted(begin, end);
    }
    ImGui::EndTooltip();
}

void vertical_space(float points) {
    ImGui::Dummy({0.0f, to_pixels(points)});
}

std::string wrap_at_spaces(std::string text, float width) {
    std::size_t line_start = 0;
    std::optional<std::size_t> last_space;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        if (i < text.size() && text[i] == '\n') {
            line_start = i + 1;
            last_space.reset();
            continue;
        }
        if (i < text.size() && text[i] != ' ') continue;

        // A word ends at i: does the line still fit with it?
        const float line_width = ImGui::CalcTextSize(text.data() + line_start, text.data() + i).x;
        if (line_width > width && last_space) {
            text[*last_space] = '\n';
            line_start = *last_space + 1;
        }
        last_space = i < text.size() ? std::optional(i) : std::nullopt;
    }
    return text;
}

// --- Text --------------------------------------------------------------------

Text::~Text() {
    Style style;
    if (m_font != nullptr) style.font(m_font);
    if (m_color) style.text(*m_color);
    if (m_is_aligned_to_frame) ImGui::AlignTextToFramePadding();

    const std::string text =
        m_is_wrapped ? wrap_at_spaces(m_text, ImGui::GetContentRegionAvail().x) : m_text;
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

Text&& Text::color(const ImVec4& color) && {
    m_color = color;
    return std::move(*this);
}
Text&& Text::muted() && {
    return std::move(*this).color(ui::colors().text_muted);
}
Text&& Text::faint() && {
    return std::move(*this).color(ui::colors().text_faint);
}
Text&& Text::error() && {
    return std::move(*this).color(ui::colors().error);
}

Text&& Text::font(ImFont* font) && {
    m_font = font;
    return std::move(*this);
}
Text&& Text::bold() && {
    return std::move(*this).font(ui::fonts().bold);
}
Text&& Text::title() && {
    return std::move(*this).font(ui::fonts().title);
}
Text&& Text::math() && {
    return std::move(*this).font(ui::fonts().math);
}

Text&& Text::wrapped() && {
    m_is_wrapped = true;
    return std::move(*this);
}

Text&& Text::aligned_to_frame() && {
    m_is_aligned_to_frame = true;
    return std::move(*this);
}

// --- Button ------------------------------------------------------------------

Button::~Button() {
    if (!m_is_drawn) draw();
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
    m_is_square = true;
    return std::move(*this);
}

Button&& Button::full_width() && {
    m_size = {-FLT_MIN, 0.0f};
    return std::move(*this);
}

Button&& Button::ghost() && {
    m_is_ghost = true;
    return std::move(*this);
}

Button&& Button::selected(bool selected) && {
    m_selected = selected;
    return std::move(*this);
}

Button&& Button::text_color(const ImVec4& color) && {
    m_text_color = color;
    return std::move(*this);
}

Button&& Button::font(ImFont* font) && {
    m_font = font;
    return std::move(*this);
}

Button&& Button::repeat() && {
    m_is_repeating = true;
    return std::move(*this);
}

Button&& Button::tooltip(std::string_view text) && {
    m_tooltip = text;
    return std::move(*this);
}

Button::operator bool() && { return draw(); }

bool Button::draw() {
    m_is_drawn = true;
    bool was_clicked = false;
    {
        Style style;
        if (m_font != nullptr) style.font(m_font);
        if (m_is_ghost)
            style.color(ImGuiCol_Button, transparent).color(ImGuiCol_Border, transparent);
        if (m_selected) style.color(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        if (m_text_color) style.text(*m_text_color);

        const float button_size = ImGui::GetFrameHeight();
        const ImVec2 size = m_is_square ? ImVec2{button_size, button_size} : m_size;
        if (m_is_repeating) ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
        was_clicked = ImGui::Button(label_with_id(m_label, m_id).c_str(), size);
        if (m_is_repeating) ImGui::PopItemFlag();
    }
    ui::tooltip(m_tooltip);  // in the regular style, not the button's
    return was_clicked;
}

// --- IconButton --------------------------------------------------------------

IconButton::~IconButton() {
    if (!m_is_drawn) draw();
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
    m_is_drawn = true;
    const float size = ImGui::GetFrameHeight();
    const bool was_clicked = ImGui::InvisibleButton(label_with_id("", m_id).c_str(), {size, size});
    ui::draw_icon(ImGui::GetWindowDrawList(), m_icon, find_item_center(),
                  ImGui::GetColorU32(m_color.value_or(ui::colors().text_muted)));
    ui::tooltip(m_tooltip);
    return was_clicked;
}

// --- Segmented ---------------------------------------------------------------

Segmented::~Segmented() {
    if (!m_is_drawn) draw();
}

float Segmented::width(std::initializer_list<std::string_view> labels) {
    float total_width = 0.0f;
    for (const std::string_view label : labels) {
        total_width += ImGui::CalcTextSize(label.data(), label.data() + label.size()).x +
                       2.0f * ImGui::GetStyle().FramePadding.x;
    }
    return total_width;
}

Segmented::operator bool() && { return draw(); }

bool Segmented::draw() {
    m_is_drawn = true;
    const IdScope id(m_id);
    // Joined: no gap between the buttons.
    const float row_spacing = ImGui::GetStyle().ItemSpacing.y;
    const Style compact_style =
        Style().style_variable(ImGuiStyleVar_ItemSpacing, ImVec2{0.0f, row_spacing});

    bool was_changed = false;
    for (std::size_t i = 0; i < m_labels.size(); ++i) {
        if (i > 0) ImGui::SameLine();
        const bool is_chosen = static_cast<int>(i) == m_selected;
        if (Button(m_labels[i])
                .selected(is_chosen)
                .text_color(is_chosen ? ui::colors().text : ui::colors().text_muted) &&
            !is_chosen) {
            m_selected = static_cast<int>(i);
            was_changed = true;
        }
    }
    return was_changed;
}

// --- Checkbox ----------------------------------------------------------------

Checkbox::~Checkbox() {
    if (!m_is_drawn) draw();
}

Checkbox&& Checkbox::tooltip(std::string_view text) && {
    m_tooltip = text;
    return std::move(*this);
}

Checkbox::operator bool() && { return draw(); }

bool Checkbox::draw() {
    m_is_drawn = true;
    const bool was_toggled = ImGui::Checkbox(m_label.c_str(), &m_value);
    ui::tooltip(m_tooltip);
    return was_toggled;
}

// --- TextInput ---------------------------------------------------------------

TextInput::~TextInput() {
    if (!m_is_drawn) draw();
}

TextInput&& TextInput::hint(std::string_view hint) && {
    m_hint = hint;
    return std::move(*this);
}

TextInput&& TextInput::width_pixels(float width) && {
    m_width = width;
    return std::move(*this);
}

TextInput&& TextInput::focus(bool focus) && {
    m_should_focus = focus;
    return std::move(*this);
}

TextInput::operator InputState() && { return draw(); }

InputState TextInput::draw() {
    m_is_drawn = true;
    if (m_width) ImGui::SetNextItemWidth(*m_width);
    if (m_should_focus) ImGui::SetKeyboardFocusHere();

    const std::string label = label_with_id("", m_id);
    InputState state;
    state.was_changed = m_hint.empty()
                            ? ImGui::InputText(label.c_str(), &m_text)
                            : ImGui::InputTextWithHint(label.c_str(), m_hint.c_str(), &m_text);
    state.was_deactivated = ImGui::IsItemDeactivated();
    state.was_submitted = state.was_deactivated && is_enter_pressed();
    return state;
}

// --- NumberFields ------------------------------------------------------------

NumberFields::~NumberFields() {
    if (!m_is_drawn) draw();
}

NumberFields&& NumberFields::fill_width() && {
    m_width = -FLT_MIN;
    return std::move(*this);
}

NumberFields&& NumberFields::width_pixels(float width) && {
    m_width = width;
    return std::move(*this);
}

NumberFields::operator InputState() && { return draw(); }

InputState NumberFields::draw() {
    m_is_drawn = true;
    if (m_width) ImGui::SetNextItemWidth(*m_width);

    // Plain text fields: one click to edit. While the text is not a number
    // ImGui keeps the old value.
    InputState state;
    state.was_changed =
        ImGui::InputScalarN(label_with_id("", m_id).c_str(), ImGuiDataType_Double, m_values.data(),
                            static_cast<int>(m_values.size()), nullptr, nullptr, "%.6g",
                            ImGuiInputTextFlags_CharsScientific);
    state.was_deactivated = ImGui::IsItemDeactivated();
    state.was_submitted = state.was_deactivated && is_enter_pressed();
    return state;
}

// --- Slider ------------------------------------------------------------------

Slider::~Slider() {
    if (!m_is_drawn) draw();
}

Slider&& Slider::width_pixels(float width) && {
    m_width = width;
    return std::move(*this);
}

Slider::operator bool() && { return draw(); }

bool Slider::draw() {
    m_is_drawn = true;
    if (m_width) ImGui::SetNextItemWidth(*m_width);

    // ImGui handles the input; the look is drawn here: a thin rail, filled
    // up to the value, and a round knob. ImGui's own frame and grab are
    // made invisible, but the grab keeps the knob's width so that values
    // map to the same positions.
    const float knob_size = to_pixels(14.0f);
    const float grab_padding = 2.0f;  // ImGui's fixed inset of the grab
    bool was_changed = false;
    {
        const Style style = Style()
                                .style_variable(ImGuiStyleVar_GrabMinSize, knob_size)
                                .style_variable(ImGuiStyleVar_FrameBorderSize, 0.0f)
                                .color(ImGuiCol_FrameBg, transparent)
                                .color(ImGuiCol_FrameBgHovered, transparent)
                                .color(ImGuiCol_FrameBgActive, transparent)
                                .color(ImGuiCol_SliderGrab, transparent)
                                .color(ImGuiCol_SliderGrabActive, transparent);
        was_changed =
            ImGui::SliderScalar(label_with_id("", m_id).c_str(), ImGuiDataType_Double, &m_value,
                                &m_min, &m_max, "", ImGuiSliderFlags_NoRoundToFormat);
    }

    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const float center_y = (min.y + max.y) / 2.0f;
    const float left = min.x + grab_padding + knob_size / 2.0f;
    const float right = max.x - grab_padding - knob_size / 2.0f;
    const double range_width = m_max - m_min;
    const auto knob_fraction = static_cast<float>(
        range_width > 0.0 ? std::clamp((m_value - m_min) / range_width, 0.0, 1.0) : 0.0);
    const float knob_x = left + (right - left) * knob_fraction;

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const float rail_thickness = to_pixels(4.0f);
    draw_list->AddRectFilled({left, center_y - rail_thickness / 2.0f},
                             {right, center_y + rail_thickness / 2.0f},
                             ImGui::GetColorU32(ImGuiCol_Border), rail_thickness / 2.0f);
    draw_list->AddRectFilled({left, center_y - rail_thickness / 2.0f},
                             {knob_x, center_y + rail_thickness / 2.0f},
                             ImGui::GetColorU32(ImGuiCol_SliderGrab, 0.6f), rail_thickness / 2.0f);

    const bool is_active = ImGui::IsItemHovered() || ImGui::IsItemActive();
    draw_list->AddCircleFilled({knob_x, center_y},
                               knob_size / 2.0f + (is_active ? to_pixels(1.0f) : 0.0f),
                               ImGui::GetColorU32(ImGuiCol_SliderGrab));
    draw_list->AddCircleFilled({knob_x, center_y}, knob_size / 2.0f - to_pixels(3.0f),
                               IM_COL32(255, 255, 255, 255));
    return was_changed;
}

// --- Section -----------------------------------------------------------------

Section::~Section() {
    if (!m_is_drawn) draw();
}

Section&& Section::open_by_default() && {
    m_is_open_by_default = true;
    return std::move(*this);
}

Section::operator bool() && { return draw(); }

bool Section::draw() {
    m_is_drawn = true;
    const Style bold = Style().font(ui::fonts().bold);
    return ImGui::CollapsingHeader(m_title.c_str(),
                                   m_is_open_by_default ? ImGuiTreeNodeFlags_DefaultOpen : 0);
}

// --- FlowRow -----------------------------------------------------------------

void FlowRow::place_next(float width) {
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    if (!m_is_first && m_row_width + spacing + width <= ImGui::GetContentRegionAvail().x) {
        ImGui::SameLine();
        m_row_width += spacing + width;
    } else {
        m_row_width = width;
    }
    m_is_first = false;
}

void FlowRow::place_next_button(std::string_view label) {
    const float text_width = ImGui::CalcTextSize(label.data(), label.data() + label.size(), true).x;
    place_next(text_width + 2.0f * ImGui::GetStyle().FramePadding.x);
}

namespace {

/// "label##id": ImGui shows the part before ## and identifies by the whole.
std::string label_with_id(std::string_view label, std::string_view id) {
    std::string text(label);
    if (!id.empty()) {
        text += "##";
        text += id;
    }
    return text;
}

ImVec2 find_item_center() {
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    return {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
}

bool is_enter_pressed() {
    return ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
}

}  // namespace
}  // namespace gc::ui
