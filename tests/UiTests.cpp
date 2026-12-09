#include "ui/AngleFormat.hpp"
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

constexpr double kPi = std::numbers::pi;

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
        gc::ui::setContext({.fonts = {font, font, font, font, font}, .pixelScale = 1.0f});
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
    bool clickAt(ImVec2 point, const std::function<bool()>& body) {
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
        const ImGuiContext& g = *ImGui::GetCurrentContext();
        return {g.StyleVarStack.Size, g.ColorStack.Size, g.FontStack.Size};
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
            Style first = Style().itemSpacing(1.0f, 2.0f);
            const Style second(std::move(first));
            EXPECT_EQ(stacks().vars, before.vars + 1);
        }
        EXPECT_EQ(stacks(), before);
    });
}

TEST_F(ImGuiFixture, StyleTakesLogicalPoints) {
    gc::ui::setContext({.fonts = gc::ui::fonts(), .pixelScale = 2.0f});
    frame([&] {
        const Style style = Style().padding(10.0f, 4.0f);
        EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.x, 20.0f);
        EXPECT_FLOAT_EQ(ImGui::GetStyle().WindowPadding.y, 8.0f);
    });
}

// --- Widgets -----------------------------------------------------------------

TEST_F(ImGuiFixture, WidgetIsDrawnOnceWhetherOrNotItsResultIsRead) {
    frame([&] {
        const float lineHeight = ImGui::GetFrameHeightWithSpacing();
        const float start = ImGui::GetCursorPosY();
        Button("ignored");
        EXPECT_FLOAT_EQ(ImGui::GetCursorPosY(), start + lineHeight);
        if (Button("read").tooltip("tip")) {
        }
        EXPECT_FLOAT_EQ(ImGui::GetCursorPosY(), start + 2.0f * lineHeight);
    });
}

TEST_F(ImGuiFixture, WidgetsLeaveTheStyleAsTheyFoundIt) {
    frame([&] {
        const Stacks before = stacks();
        Text("plain");
        Text("styled").bold().muted().wrapped().alignedToFrame();
        Button("styled").ghost().selected().textColor({1.0f, 0.0f, 0.0f, 1.0f}).font(gc::ui::fonts().bold).repeat();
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
    EXPECT_TRUE(clickAt(middle, [] { return static_cast<bool>(Button("press")); }));
    EXPECT_FALSE(clickAt({390.0f, 290.0f}, [] { return static_cast<bool>(Button("press")); }));
}

TEST_F(ImGuiFixture, SegmentedChoosesTheClickedLabel) {
    int selected = 0;
    ImVec2 second;
    frame([&] {
        Segmented("unit", {"deg", "rad"}, selected);
        second = center(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());  // the last button
    });
    EXPECT_TRUE(clickAt(second, [&] { return static_cast<bool>(Segmented("unit", {"deg", "rad"}, selected)); }));
    EXPECT_EQ(selected, 1);
    // The chosen label again: nothing changes.
    EXPECT_FALSE(clickAt(second, [&] { return static_cast<bool>(Segmented("unit", {"deg", "rad"}, selected)); }));
    EXPECT_EQ(selected, 1);
}

TEST_F(ImGuiFixture, FlowRowWrapsWhenTheNextItemDoesNotFit) {
    frame([&] {
        FlowRow row;
        row.nextButton("a");
        Button("a");
        const float firstRow = ImGui::GetItemRectMin().y;
        row.nextButton("b");
        Button("b");
        EXPECT_FLOAT_EQ(ImGui::GetItemRectMin().y, firstRow);  // fits next to "a"

        row.next(1000.0f);  // wider than the window
        ImGui::Dummy({1000.0f, 10.0f});
        EXPECT_GT(ImGui::GetItemRectMin().y, firstRow);
    });
}

// --- Angle formatting ----------------------------------------------------------

TEST(AngleFormat, DegreesArePlainNumbers) {
    EXPECT_EQ(gc::ui::formatDegrees(30.0), "30");
    EXPECT_EQ(gc::ui::formatDegrees(-22.5), "-22.5");
    EXPECT_EQ(gc::ui::formatDegrees(1e-15), "0");
}

TEST(AngleFormat, RadiansAreFractionsOfPiWhenPossible) {
    EXPECT_EQ(gc::ui::formatRadians(kPi / 6.0), "pi/6");
    EXPECT_EQ(gc::ui::formatRadians(-3.0 * kPi / 4.0), "-3pi/4");
    EXPECT_EQ(gc::ui::formatRadians(kPi), "pi");
    EXPECT_EQ(gc::ui::formatRadians(2.0 * kPi), "2pi");
    EXPECT_EQ(gc::ui::formatRadians(0.0), "0");
    EXPECT_EQ(gc::ui::formatRadians(1.0), "1");  // not a simple fraction of π
}

TEST_F(ImGuiFixture, WrappingBreaksOnlyAtSpaces) {
    frame([] {
        const float digit = ImGui::CalcTextSize("0").x;
        // Room for about six characters: "3.25 + 4.5" breaks at a space,
        // never inside a number.
        EXPECT_EQ(gc::ui::wrapAtSpaces("3.25 + 4.5", 6.5f * digit), "3.25 +\n4.5");
        EXPECT_EQ(gc::ui::wrapAtSpaces("123.456789", 3.0f * digit), "123.456789");  // one word stays whole
        EXPECT_EQ(gc::ui::wrapAtSpaces("a b", 100.0f * digit), "a b");
    });
}
