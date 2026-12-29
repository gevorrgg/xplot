#include "ui/AngleFormat.hpp"
#include "ui/Sidebar.hpp"
#include "ui/Theme.hpp"
#include "ui/ThemeSwitch.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Style.hpp"
#include "ui/widgets/Widgets.hpp"

#include <gtest/gtest.h>

#include <imgui.h>
#include <imgui_internal.h>

#include <functional>
#include <numbers>

using gc::ui::Button;
using gc::ui::FlowRow;
using gc::ui::Segmented;
using gc::ui::Style;
using gc::ui::Text;

namespace {

constexpr double pi = std::numbers::pi;

/// A headless ImGui context: no window, no renderer, the default font. Each
/// frame() draws its body inside one fixed window at the top left.
class ImGuiFixture : public ::testing::Test {
protected:
    void SetUp() override {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {800.0f, 600.0f};
        io.DeltaTime = 1.0f / 60.0f;
        ImFont* font = io.Fonts->AddFontDefault();
        unsigned char* pixels = nullptr;
        int width = 0;
        int height = 0;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
        gc::ui::set_context({.fonts = {font, font, font, font, font}, .pixel_scale = 1.0f});
    }

    void TearDown() override { ImGui::DestroyContext(); }

    void frame(const std::function<void()>& body) {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({0.0f, 0.0f});
        ImGui::SetNextWindowSize({400.0f, 300.0f});
        ImGui::Begin("test", nullptr, ImGuiWindowFlags_NoDecoration);
        body();
        ImGui::End();
        ImGui::Render();
    }

    /// Moves the mouse to @p point, then presses and releases the left
    /// button, a frame each (ImGui applies at most one such change per
    /// frame); true if any frame's @p body reported a click.
    bool click_at(ImVec2 point, const std::function<bool()>& body) {
        ImGuiIO& io = ImGui::GetIO();
        bool clicked = false;
        const auto step = [&] { frame([&] { clicked = body() || clicked; }); };
        io.AddMousePosEvent(point.x, point.y);
        step();
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        step();
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        step();
        return clicked;
    }

    /// Sizes of ImGui's style stacks: they must be back where they were
    /// after every widget.
    struct Stacks {
        int vars;
        int colors;
        int fonts;
        bool operator==(const Stacks&) const = default;
    };
    static Stacks stacks() {
        const ImGuiContext& context = *ImGui::GetCurrentContext();
        return {context.StyleVarStack.Size, context.ColorStack.Size, context.FontStack.Size};
    }
};

ImVec2 center(ImVec2 min, ImVec2 max) { return {(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f}; }

}  // namespace

// --- Style -------------------------------------------------------------------

TEST_F(ImGuiFixture, StyleAppliesUntilTheEndOfItsScope) {
    frame([&] {
        const Stacks before = stacks();
        const float padding = ImGui::GetStyle().WindowPadding.x;
        {
            const Style style = Style().padding(31.0f, 7.0f).text({1.0f, 0.0f, 0.0f, 1.0f});
            EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, 31.0f);
            EXPECT_FLOAT_EQ(ImGui::GetStyle().Colors[ImGuiCol_Text].x, 1.0f);
        }
        EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, padding);
        EXPECT_EQ(stacks(), before);
    });
}

TEST_F(ImGuiFixture, StyleCanBeRestoredEarlyOnce) {
    frame([&] {
        const Stacks before = stacks();
        {
            Style style = Style().rounding(5.0f).font(gc::ui::fonts().bold).alpha(0.5f);
            style.restore();
            EXPECT_EQ(stacks(), before);
        }  // the destructor must not pop again
        EXPECT_EQ(stacks(), before);
    });
}

TEST_F(ImGuiFixture, MovedStyleIsRestoredOnlyByItsNewOwner) {
    frame([&] {
        const Stacks before = stacks();
        {
            Style first = Style().item_spacing(1.0f, 2.0f);
            const Style second(std::move(first));
            EXPECT_EQ(stacks().vars, before.vars + 1);
        }
        EXPECT_EQ(stacks(), before);
    });
}

TEST_F(ImGuiFixture, StyleTakesLogicalPoints) {
    gc::ui::set_context({.fonts = gc::ui::fonts(), .pixel_scale = 2.0f});
    frame([&] {
        const Style style = Style().padding(10.0f, 4.0f);
        EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, 20.0f);
        EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.y, 8.0f);
    });
}

// --- Widgets -----------------------------------------------------------------

TEST_F(ImGuiFixture, WidgetIsDrawnOnceWhetherOrNotItsResultIsRead) {
    frame([&] {
        const float line_height = ImGui::GetFrameHeightWithSpacing();
        const float start = ImGui::GetCursorPosY();
        Button("ignored");
        EXPECT_FLOAT_EQ(ImGui::GetCursorPosY(), start + line_height);
        if (Button("read").tooltip("tip")) {
        }
        EXPECT_FLOAT_EQ(ImGui::GetCursorPosY(), start + 2.0f * line_height);
    });
}

TEST_F(ImGuiFixture, WidgetsLeaveTheStyleAsTheyFoundIt) {
    frame([&] {
        const Stacks before = stacks();
        Text("plain");
        Text("styled").bold().muted().wrapped().aligned_to_frame();
        Button("styled")
            .ghost()
            .selected()
            .text_color({1.0f, 0.0f, 0.0f, 1.0f})
            .font(gc::ui::fonts().bold)
            .repeat();
        int selected = 0;
        Segmented("unit", {"a", "b"}, selected);
        EXPECT_EQ(stacks(), before);
    });
}

TEST_F(ImGuiFixture, ButtonReportsAClick) {
    ImVec2 middle;
    frame([&] {
        Button("press");
        middle = center(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    });
    EXPECT_TRUE(click_at(middle, [] { return static_cast<bool>(Button("press")); }));
    EXPECT_FALSE(click_at({390.0f, 290.0f}, [] { return static_cast<bool>(Button("press")); }));
}

TEST_F(ImGuiFixture, SegmentedChoosesTheClickedLabel) {
    int selected = 0;
    ImVec2 second;
    frame([&] {
        Segmented("unit", {"deg", "rad"}, selected);
        second = center(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());  // the last button
    });
    EXPECT_TRUE(click_at(
        second, [&] { return static_cast<bool>(Segmented("unit", {"deg", "rad"}, selected)); }));
    EXPECT_EQ(selected, 1);
    // The chosen label again: nothing changes.
    EXPECT_FALSE(click_at(
        second, [&] { return static_cast<bool>(Segmented("unit", {"deg", "rad"}, selected)); }));
    EXPECT_EQ(selected, 1);
}

TEST_F(ImGuiFixture, FlowRowWrapsWhenTheNextItemDoesNotFit) {
    frame([&] {
        FlowRow row;
        row.place_next_button("a");
        Button("a");
        const float first_row = ImGui::GetItemRectMin().y;
        row.place_next_button("b");
        Button("b");
        EXPECT_FLOAT_EQ(ImGui::GetItemRectMin().y, first_row);  // fits next to "a"

        row.place_next(1000.0f);  // wider than the window
        ImGui::Dummy({1000.0f, 10.0f});
        EXPECT_GT(ImGui::GetItemRectMin().y, first_row);
    });
}

// --- Angle formatting ----------------------------------------------------------

TEST(AngleFormat, DegreesArePlainNumbers) {
    EXPECT_EQ(gc::ui::format_degrees(30.0), "30");
    EXPECT_EQ(gc::ui::format_degrees(-22.5), "-22.5");
    EXPECT_EQ(gc::ui::format_degrees(1e-15), "0");
}

TEST(AngleFormat, RadiansAreFractionsOfPiWhenPossible) {
    EXPECT_EQ(gc::ui::format_radians(pi / 6.0), "pi/6");
    EXPECT_EQ(gc::ui::format_radians(-3.0 * pi / 4.0), "-3pi/4");
    EXPECT_EQ(gc::ui::format_radians(pi), "pi");
    EXPECT_EQ(gc::ui::format_radians(2.0 * pi), "2pi");
    EXPECT_EQ(gc::ui::format_radians(0.0), "0");
    EXPECT_EQ(gc::ui::format_radians(1.0), "1");  // not a simple fraction of π
}

TEST_F(ImGuiFixture, WrappingBreaksOnlyAtSpaces) {
    frame([] {
        const float digit = ImGui::CalcTextSize("0").x;
        // Room for about six characters: "3.25 + 4.5" breaks at a space,
        // never inside a number.
        EXPECT_EQ(gc::ui::wrap_at_spaces("3.25 + 4.5", 6.5f * digit), "3.25 +\n4.5");
        EXPECT_EQ(gc::ui::wrap_at_spaces("123.456789", 3.0f * digit),
                  "123.456789");  // one word stays whole
        EXPECT_EQ(gc::ui::wrap_at_spaces("a b", 100.0f * digit), "a b");
    });
}

/// A docked sidebar in a 1000 × 600 window, with a mouse.
class SidebarFixture : public ImGuiFixture {
protected:
    using Sidebar = gc::ui::Sidebar;
    static constexpr sf::Vector2f window{1000.0f, 600.0f};

    void SetUp() override {
        ImGuiFixture::SetUp();
        ImGui::GetIO().DisplaySize = {window.x, window.y};
        draw();
    }

    void draw(int frames = 2) {
        for (; frames > 0; --frames) {
            ImGui::NewFrame();
            sidebar.draw({.graphs = graphs,
                          .parameters = parameters,
                          .viewport = viewport,
                          .basis = basis,
                          .show_basis_vectors = show_vectors});
            cursor = ImGui::GetMouseCursor();
            ImGui::Render();
        }
    }
    void move_to(float x) {
        ImGui::GetIO().AddMousePosEvent(x, 300.0f);
        draw();
    }
    void button(bool down) {
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, down);
        draw();
    }

    Sidebar sidebar{Sidebar::Placement::Docked, "Ctrl+B"};
    gc::plot::GraphList graphs;
    gc::plot::Parameters parameters;
    gc::plot::Viewport viewport;
    gc::plot::AnimatedBasis basis;
    bool show_vectors = false;
    ImGuiMouseCursor cursor = ImGuiMouseCursor_Arrow;
};

TEST_F(SidebarFixture, WidthDoesNotFollowTheWindow) {
    EXPECT_FLOAT_EQ(sidebar.width(1000.0f), Sidebar::default_width);
    EXPECT_FLOAT_EQ(sidebar.width(3000.0f), Sidebar::default_width);
}

TEST_F(SidebarFixture, DraggingTheEdgeResizes) {
    move_to(Sidebar::default_width + 2.0f);
    EXPECT_EQ(cursor, ImGuiMouseCursor_ResizeEW);
    EXPECT_TRUE(sidebar.covers({Sidebar::default_width + 2.0f, 300.0f}, window));
    button(true);
    move_to(452.0f);
    EXPECT_FLOAT_EQ(sidebar.width(window.x), 450.0f);
    EXPECT_FLOAT_EQ(sidebar.reserved_width(window.x), 450.0f);
    EXPECT_TRUE(sidebar.covers({900.0f, 300.0f}, window));  // the plot must not react

    move_to(990.0f);  // leaves room for the plot
    EXPECT_FLOAT_EQ(sidebar.width(window.x), window.x - Sidebar::min_plot_width);
    move_to(602.0f);
    button(false);
    move_to(800.0f);  // released: no longer follows
    EXPECT_FLOAT_EQ(sidebar.width(window.x), 600.0f);
    EXPECT_FALSE(sidebar.covers({900.0f, 300.0f}, window));

    // A narrow window squeezes the panel; a wide one gives its width back.
    EXPECT_FLOAT_EQ(sidebar.width(760.0f), 460.0f);
    EXPECT_FLOAT_EQ(sidebar.width(1400.0f), 600.0f);
}

TEST_F(SidebarFixture, DraggingFarLeftHidesAndBackShows) {
    move_to(Sidebar::default_width);
    button(true);
    move_to(200.0f);  // below the minimum, but not by half
    EXPECT_TRUE(sidebar.is_shown());
    EXPECT_FLOAT_EQ(sidebar.width(window.x), Sidebar::min_width);
    move_to(100.0f);
    EXPECT_FALSE(sidebar.is_shown());
    draw(60);  // slides out entirely, with the button still held
    move_to(400.0f);
    EXPECT_TRUE(sidebar.is_shown());
    EXPECT_FLOAT_EQ(sidebar.width(window.x), 400.0f);
    move_to(50.0f);
    button(false);
    draw(60);
    EXPECT_FALSE(sidebar.is_shown());
    EXPECT_FLOAT_EQ(sidebar.reserved_width(window.x), 0.0f);
}

TEST_F(SidebarFixture, FloatingPanelIsDraggedBackFromOutsideTheWindow) {
    sidebar = Sidebar(Sidebar::Placement::Floating, "Cmd+B");
    draw();
    const float margin = Sidebar::island_margin;
    move_to(margin + Sidebar::default_width);
    button(true);
    move_to(50.0f);
    draw(60);
    EXPECT_FALSE(sidebar.is_shown());
    move_to(margin + 400.0f);
    EXPECT_TRUE(sidebar.is_shown());
    EXPECT_FLOAT_EQ(sidebar.width(window.x), 400.0f);
    button(false);
}

TEST_F(SidebarFixture, DoubleClickOnTheEdgeRestoresTheWidth) {
    move_to(Sidebar::default_width);
    button(true);
    move_to(500.0f);
    button(false);
    draw(60);
    for (const bool down : {true, false, true, false}) button(down);
    EXPECT_FLOAT_EQ(sidebar.width(window.x), Sidebar::default_width);
}

TEST(ThemeSwitch, FollowsTheSystemUntilToggled) {
    gc::ui::ThemeSwitch theme(10.0f);
    theme.follow_system(true);
    EXPECT_TRUE(theme.is_dark());
    theme.toggle();  // the button: light, although the system is dark
    EXPECT_FALSE(theme.is_dark());
    theme.follow_system(true);  // the system has not changed: the choice stays
    EXPECT_FALSE(theme.is_dark());
    theme.follow_system(false);
    theme.follow_system(true);  // the system changed: follow it again
    EXPECT_TRUE(theme.is_dark());
}

TEST_F(ImGuiFixture, ThemeButtonShowsAtStartThenHidesUntilTheMouseComesNear) {
    gc::ui::ThemeSwitch theme(10.0f);
    const sf::Vector2f window(800.0f, 600.0f);
    const auto run = [&](double seconds) {
        for (double elapsed_seconds = 0.0; elapsed_seconds < seconds; elapsed_seconds += 0.05)
            frame([&] { theme.draw(0.05, window); });
    };
    ImGui::GetIO().AddMousePosEvent(100.0f, 400.0f);  // far from the corner

    EXPECT_EQ(theme.opacity(), 1.0f);  // visible from the start
    EXPECT_TRUE(theme.is_animating());  // it needs frames to fade later
    run(gc::ui::ThemeSwitch::intro_seconds - 0.2);
    EXPECT_EQ(theme.opacity(), 1.0f);
    run(0.2 + gc::ui::ThemeSwitch::fade_seconds + 0.1);
    EXPECT_EQ(theme.opacity(), 0.0f);
    EXPECT_FALSE(theme.covers({780.0f, 20.0f}, window));  // hidden: the plot gets the clicks
    EXPECT_FALSE(theme.is_animating());

    ImGui::GetIO().AddMousePosEvent(760.0f, 60.0f);  // into the top right corner
    run(gc::ui::ThemeSwitch::fade_seconds + 0.1);
    EXPECT_EQ(theme.opacity(), 1.0f);
    EXPECT_TRUE(theme.covers({780.0f, 20.0f}, window));
    EXPECT_FALSE(theme.is_animating());  // stays while the mouse is near

    ImGui::GetIO().AddMousePosEvent(100.0f, 400.0f);  // away again: it lingers, then fades
    run(gc::ui::ThemeSwitch::linger_seconds - 0.2);
    EXPECT_GT(theme.opacity(), 0.0f);
    run(0.2 + gc::ui::ThemeSwitch::fade_seconds + 0.1);
    EXPECT_EQ(theme.opacity(), 0.0f);
}

TEST_F(ImGuiFixture, ThemeButtonSwitchesTheTheme) {
    gc::ui::ThemeSwitch theme(10.0f);
    theme.follow_system(false);
    const sf::Vector2f window(800.0f, 600.0f);
    // The 32-point button sits 10 points from the top right corner.
    click_at({800.0f - 10.0f - 16.0f, 10.0f + 16.0f}, [&] {
        theme.draw(1.0 / 60.0, window);
        return false;
    });
    EXPECT_TRUE(theme.is_dark());
}

TEST_F(ImGuiFixture, ChangingTheScaleKeepsTheColorsAndDoesNotAddUp) {
    gc::ui::apply_theme(1.0f);
    gc::ui::set_dark_theme(true);
    const ImVec2 padding = ImGui::GetStyle().WindowPadding;
    const ImVec4 background = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];

    gc::ui::apply_theme(2.0f);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, 2.0f * padding.x);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].x, background.x);
    EXPECT_TRUE(gc::ui::colors().is_dark);

    gc::ui::apply_theme(1.0f);
    EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, padding.x);
    gc::ui::set_dark_theme(false);
}

TEST_F(ImGuiFixture, DarkThemeSwitchesTheColors) {
    gc::ui::set_dark_theme(true);
    EXPECT_TRUE(gc::ui::colors().is_dark);
    EXPECT_GT(gc::ui::colors().text.x, 0.8f);  // light text
    EXPECT_LT(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].x, 0.2f);  // on a dark panel
    EXPECT_NE(gc::ui::display_color(sf::Color(40, 40, 48)), sf::Color(40, 40, 48));

    gc::ui::set_dark_theme(false);
    EXPECT_FALSE(gc::ui::colors().is_dark);
    EXPECT_LT(gc::ui::colors().text.x, 0.2f);
    EXPECT_EQ(ImGui::GetStyle().Colors[ImGuiCol_WindowBg].x, 1.0f);
    EXPECT_EQ(gc::ui::display_color(sf::Color(40, 40, 48)), sf::Color(40, 40, 48));
}
