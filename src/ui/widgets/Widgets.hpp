#pragma once

/// @file Widgets.hpp
/// @brief The interface's building blocks: text, buttons, fields, sections.
///
/// Every widget is configured by a chain of calls on a temporary and drawn
/// when its result is read — or, if it is not, at the end of the statement:
///
/// @code
/// Text("Examples").bold();
/// if (Button("Reset").tooltip("Back to the origin")) viewport.reset();
/// if (IconButton(Icon::Sidebar, "hide").tooltip("Hide sidebar")) hide();
/// const InputState source_input = TextInput("source", text).hint("e.g. sin(x)");
/// @endcode
///
/// The settings exist only on temporaries, so a widget cannot be kept in a
/// variable and drawn later, out of order. Lengths are in logical points
/// unless the name says pixels.

#include "ui/widgets/Icons.hpp"

#include <imgui.h>

#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gc::ui {

/// Shows @p text in a tooltip for the last item while it is hovered.
///
/// The tooltip is anchored to the item, not to the mouse: centred below it
/// (above it when there is no room below), kept inside the window, and it
/// stays put while the cursor moves over the item.
void tooltip(std::string_view text);

/// Empty vertical space of @p points.
void vertical_space(float points);

/// @p text with line breaks at spaces so that no line is wider than
/// @p width in the current font; a single word wider than that stays whole.
/// Text(…).wrapped() uses it. (ImGui's own wrapping also breaks after `.`
/// and `,`, which splits numbers in formulas: `3.5` into `3.` and `5`.)
[[nodiscard]] std::string wrap_at_spaces(std::string text, float width);

// --- Text --------------------------------------------------------------------

/// A line or paragraph of text.
class Text {
public:
    /// A widget that shows @p text.
    explicit Text(std::string_view text) : m_text(text) {}
    Text(const Text&) = delete;
    Text& operator=(const Text&) = delete;
    ~Text();

    Text&& color(const ImVec4& color) &&;  ///< the theme's text color if not set
    Text&& muted() &&;                     ///< secondary information
    Text&& faint() &&;                     ///< barely there
    Text&& error() &&;                     ///< a problem the user should fix

    Text&& font(ImFont* font) &&;  ///< the regular font if not set
    Text&& bold() &&;              ///< emphasis, e.g. a heading
    Text&& title() &&;             ///< the largest font, for the app's name
    Text&& math() &&;              ///< the formula font

    /// Wraps at the right edge instead of running past it.
    Text&& wrapped() &&;
    /// Vertically centred on a row of buttons or fields.
    Text&& aligned_to_frame() &&;

private:
    std::string m_text;
    std::optional<ImVec4> m_color;
    ImFont* m_font = nullptr;
    bool m_is_wrapped = false;
    bool m_is_aligned_to_frame = false;
};

// --- Buttons -----------------------------------------------------------------

/// A push button with a text label.
class Button {
public:
    /// A button that says @p label.
    explicit Button(std::string_view label) : m_label(label) {}
    Button(const Button&) = delete;
    Button& operator=(const Button&) = delete;
    ~Button();

    /// Tells apart buttons with the same label in one window.
    Button&& id(std::string_view id) &&;
    /// Exact size; 0 fits the label.
    Button&& size(ImVec2 pixels) &&;
    /// As tall as a field and as wide as it is tall: for one-glyph labels.
    Button&& square() &&;
    /// Takes the rest of the row.
    Button&& full_width() &&;
    /// Text only: no fill and no border.
    Button&& ghost() &&;
    /// Drawn pressed, e.g. the chosen option of a group.
    Button&& selected(bool selected = true) &&;
    /// The color of the label; the theme's if not set.
    Button&& text_color(const ImVec4& color) &&;
    /// The font of the label; the regular one if not set.
    Button&& font(ImFont* font) &&;
    /// Keeps firing while held down, like a key that repeats.
    Button&& repeat() &&;
    /// Text shown while the button is hovered.
    Button&& tooltip(std::string_view text) &&;

    /// Draws the button; true on the frame it is clicked.
    explicit operator bool() &&;

private:
    bool draw();

    std::string m_label;
    std::string m_id;
    ImVec2 m_size{0.0f, 0.0f};
    bool m_is_square = false;
    bool m_is_ghost = false;
    bool m_selected = false;
    bool m_is_repeating = false;
    std::optional<ImVec4> m_text_color;
    ImFont* m_font = nullptr;
    std::string m_tooltip;
    bool m_is_drawn = false;
};

/// A button that is just an icon: no frame and no hover effect, the size of
/// a square button.
class IconButton {
public:
    /// A button with @p icon; @p id tells it apart from others in the window.
    IconButton(Icon icon, std::string_view id) : m_icon(icon), m_id(id) {}
    IconButton(const IconButton&) = delete;
    IconButton& operator=(const IconButton&) = delete;
    ~IconButton();

    /// The color of the icon; the theme's if not set.
    IconButton&& color(const ImVec4& color) &&;
    /// Text shown while the button is hovered.
    IconButton&& tooltip(std::string_view text) &&;

    /// Draws the button; true on the frame it is clicked.
    explicit operator bool() &&;

private:
    bool draw();

    Icon m_icon;
    std::string m_id;
    std::optional<ImVec4> m_color;
    std::string m_tooltip;
    bool m_is_drawn = false;
};

/// A row of joined buttons of which one is chosen, like ° | rad.
class Segmented {
public:
    /// @param id       tells this control apart from others in the window.
    /// @param labels   the options, left to right.
    /// @param selected index of the chosen label; updated on a click.
    Segmented(std::string_view id, std::initializer_list<std::string_view> labels, int& selected)
        : m_id(id), m_labels(labels), m_selected(selected) {}
    Segmented(const Segmented&) = delete;
    Segmented& operator=(const Segmented&) = delete;
    ~Segmented();

    /// Width the control will take with @p labels, in pixels: for laying
    /// out the items before it.
    [[nodiscard]] static float width(std::initializer_list<std::string_view> labels);

    /// Draws the control; true on the frame another label is chosen.
    explicit operator bool() &&;

private:
    bool draw();

    std::string m_id;
    std::vector<std::string_view> m_labels;
    int& m_selected;
    bool m_is_drawn = false;
};

/// A check box with a label.
class Checkbox {
public:
    /// A box that shows and changes @p value.
    Checkbox(std::string_view label, bool& value) : m_label(label), m_value(value) {}
    Checkbox(const Checkbox&) = delete;
    Checkbox& operator=(const Checkbox&) = delete;
    ~Checkbox();

    /// Text shown while the box is hovered.
    Checkbox&& tooltip(std::string_view text) &&;

    /// Draws the box; true on the frame it is toggled.
    explicit operator bool() &&;

private:
    bool draw();

    std::string m_label;
    bool& m_value;
    std::string m_tooltip;
    bool m_is_drawn = false;
};

// --- Fields ------------------------------------------------------------------

/// What happened to a field this frame.
struct InputState {
    bool was_changed = false;      ///< the value was edited
    bool was_submitted = false;    ///< Enter was pressed to leave it
    bool was_deactivated = false;  ///< the user left it (Enter, Tab or a click elsewhere)
};

/// A single-line text field.
class TextInput {
public:
    /// A field that shows and edits @p text; @p id tells it apart from others.
    TextInput(std::string_view id, std::string& text) : m_id(id), m_text(text) {}
    TextInput(const TextInput&) = delete;
    TextInput& operator=(const TextInput&) = delete;
    ~TextInput();

    /// Grey text shown while the field is empty.
    TextInput&& hint(std::string_view hint) &&;
    /// Exact width, in physical pixels.
    TextInput&& width_pixels(float width) &&;
    /// Puts the keyboard cursor in the field when @p focus is true.
    TextInput&& focus(bool focus) &&;

    /// Draws the field.
    operator InputState() &&;  // NOLINT(google-explicit-constructor): reads like a result

private:
    InputState draw();

    std::string m_id;
    std::string& m_text;
    std::string m_hint;
    std::optional<float> m_width;
    bool m_should_focus = false;
    bool m_is_drawn = false;
};

/// A row of number fields side by side, e.g. the components of a vector.
class NumberFields {
public:
    /// One field for each of @p values, which they show and edit.
    NumberFields(std::string_view id, std::span<double> values) : m_id(id), m_values(values) {}
    /// A single field.
    NumberFields(std::string_view id, double& value) : m_id(id), m_values(&value, 1) {}
    NumberFields(const NumberFields&) = delete;
    NumberFields& operator=(const NumberFields&) = delete;
    ~NumberFields();

    /// Takes the rest of the row.
    NumberFields&& fill_width() &&;
    /// Width of the whole row of fields, in physical pixels.
    NumberFields&& width_pixels(float width) &&;

    /// Draws the fields.
    operator InputState() &&;  // NOLINT(google-explicit-constructor): reads like a result

private:
    InputState draw();

    std::string m_id;
    std::span<double> m_values;
    std::optional<float> m_width;
    bool m_is_drawn = false;
};

/// A horizontal slider for a number between two bounds.
class Slider {
public:
    /// A slider that shows and changes @p value, from @p min to @p max.
    Slider(std::string_view id, double& value, double min, double max)
        : m_id(id), m_value(value), m_min(min), m_max(max) {}
    Slider(const Slider&) = delete;
    Slider& operator=(const Slider&) = delete;
    ~Slider();

    /// Exact width, in physical pixels.
    Slider&& width_pixels(float width) &&;

    /// Draws the slider; true while it changes the value.
    explicit operator bool() &&;

private:
    bool draw();

    std::string m_id;
    double& m_value;
    double m_min;
    double m_max;
    std::optional<float> m_width;
    bool m_is_drawn = false;
};

// --- Structure ---------------------------------------------------------------

/// A collapsible section header: what follows belongs to it while it is open.
class Section {
public:
    /// A header that says @p title.
    explicit Section(std::string_view title) : m_title(title) {}
    Section(const Section&) = delete;
    Section& operator=(const Section&) = delete;
    ~Section();

    /// Open the first time it is shown.
    Section&& open_by_default() &&;

    /// Draws the header; true while the section is open.
    explicit operator bool() &&;

private:
    bool draw();

    std::string m_title;
    bool m_is_open_by_default = false;
    bool m_is_drawn = false;
};

/// Lays out items of varying width in rows, starting a new row when the
/// next item does not fit:
///
/// @code
/// FlowRow row;
/// for (const auto& name : names) {
///     row.place_next_button(name);
///     if (Button(name)) …
/// }
/// @endcode
class FlowRow {
public:
    /// Places the next item, @p width pixels wide.
    void place_next(float width);
    /// Places the next item, a button labelled @p label in the current font.
    void place_next_button(std::string_view label);

private:
    bool m_is_first = true;
    float m_row_width = 0.0f;
};

/// Gives the widgets drawn while it exists their own ID namespace, so a
/// list of identical rows does not mix up their state.
class IdScope {
public:
    /// Starts the scope; @p id is unique among its neighbours.
    explicit IdScope(int id) { ImGui::PushID(id); }
    /// The same with a text for an id.
    explicit IdScope(std::string_view id) { ImGui::PushID(id.data(), id.data() + id.size()); }
    IdScope(const IdScope&) = delete;
    IdScope& operator=(const IdScope&) = delete;
    ~IdScope() { ImGui::PopID(); }
};

/// Indents the widgets drawn while it exists by @p pixels.
class Indented {
public:
    /// Starts the indent; the end of the scope ends it.
    explicit Indented(float pixels) : m_pixels(pixels) { ImGui::Indent(m_pixels); }
    Indented(const Indented&) = delete;
    Indented& operator=(const Indented&) = delete;
    ~Indented() { ImGui::Unindent(m_pixels); }

private:
    float m_pixels;
};

}  // namespace gc::ui
