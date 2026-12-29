#pragma once

/// @file Containers.hpp
/// @brief Windows and boxes that other widgets are drawn into.
///
/// Each container begins in its constructor and ends in its destructor, so
/// its contents are simply the code in between:
///
/// @code
/// {
///     const Card card("card", {.accent = graph.color()});
///     Text("y = sin(x)").math();
/// }  // the card ends here
/// @endcode

#include "ui/widgets/Style.hpp"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/Rect.hpp>

#include <imgui.h>

#include <optional>
#include <string>
#include <string_view>

namespace gc::ui {

/// How an Island looks.
struct IslandOptions {
    /// Where it is, in physical pixels from the top left of the window.
    sf::FloatRect bounds;
    /// Corner radius in logical points; 0 for a square window.
    float rounding = 0.0f;
    /// A slightly translucent background, so the plot shows through, and a
    /// hairline edge; otherwise the theme's opaque window.
    bool translucent = false;
    /// A soft drop shadow around it.
    bool shadow = false;
    /// Opacity of the window and everything in it, 0 … 1.
    float alpha = 1.0f;
    /// Padding inside, in logical points; the theme's when not set.
    std::optional<ImVec2> padding = std::nullopt;
    /// Shows ImGui's own scrollbar when the content does not fit.
    bool scrollbar = true;
    /// Makes the content exactly as wide as the window: needed when a child
    /// reaches into the padding (ScrollArea does), which the window would
    /// otherwise count as overflow and scroll sideways on a horizontal swipe.
    bool lock_content_width = false;
};

/// A fixed window floating over the plot: the sidebar and the button that
/// brings it back. Its style applies to the window itself, not to the
/// tooltips and popups opened from it.
class Island {
public:
    /// Opens the window; what is drawn until the end of the scope is inside.
    /// @p id tells it apart from other windows.
    Island(std::string_view id, const IslandOptions& options);
    Island(const Island&) = delete;
    Island& operator=(const Island&) = delete;
    ~Island();

private:
    Style m_alpha;  ///< lasts while the island's contents are drawn
};

/// How a Card looks.
struct CardOptions {
    /// A colored strip along the left edge.
    std::optional<sf::Color> accent = std::nullopt;
    /// Opacity of the strip, 0 … 1.
    float accent_alpha = 1.0f;
};

/// A rounded, bordered box that grows to fit its contents.
class Card {
public:
    /// Opens the box; what is drawn until the end of the scope is inside.
    /// @p id tells it apart from other cards in the window.
    explicit Card(std::string_view id, const CardOptions& options = {});
    Card(const Card&) = delete;
    Card& operator=(const Card&) = delete;
    ~Card();

private:
    void draw_accent() const;

    CardOptions m_options;
};

/// What a ScrollArea remembers between frames.
struct ScrollState {
    float target_scroll = 0.0f;  ///< where smooth scrolling is heading
    std::optional<float>
        last_applied_scroll;       ///< the position set last frame, to notice other scrolling
    float scrollbar_alpha = 0.0f;  ///< 0 hidden … 1 shown
};

/// A vertically scrolling area that scrolls smoothly and shows its scrollbar
/// only when wanted, like macOS overlay scrollbars.
///
/// Wheel and trackpad input moves a target and the view glides towards it.
/// The scrollbar appears while the cursor is near it or drags it. The area
/// reaches into the window's right padding, so the scrollbar sits near the
/// edge with a gap between it and the content.
class ScrollArea {
public:
    /// Time constant of smooth scrolling: after this long 63 % of the
    /// remaining distance is covered.
    static constexpr double scroll_seconds = 0.075;

    /// @param id           ImGui's name for the area.
    /// @param state        what the area remembers between frames; owned by the caller.
    /// @param height_pixels the height; negative leaves that much room below.
    ScrollArea(std::string_view id, ScrollState& state, float height_pixels);
    ScrollArea(const ScrollArea&) = delete;
    ScrollArea& operator=(const ScrollArea&) = delete;
    ~ScrollArea();

private:
    void update_scrollbar_visibility();
    void scroll_smoothly();

    ScrollState& m_state;
};

}  // namespace gc::ui
