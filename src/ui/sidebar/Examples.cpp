#include "ui/sidebar/Examples.hpp"

#include "math/Formatter.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Style.hpp"
#include "ui/widgets/Widgets.hpp"

#include <array>
#include <string>
#include <string_view>

namespace gc::ui {
namespace {

constexpr std::array<std::string_view, 11> kExamples{
    "sin(x)",    "x^2 - 2",            "1/x",           "sqrt(abs(x))", "e^(-x^2)", "tan(x)",
    "x^3 - 3x",  "floor(x)",           "a sin(bx)",     "(cos(3t), sin(2t))",     "x^2 + y^2 = 4",
};

}  // namespace

void drawExamples(plot::GraphList& graphs) {
    Text("Examples").bold();

    const Style math_font = Style().font(fonts().mathSmall);
    FlowRow row;
    for (const std::string_view example : kExamples) {
        const std::string label = math::toPrettyMath(example);
        row.place_next_button(label);
        if (Button(label).id(example)) graphs.add(std::string(example));
    }
}

}  // namespace gc::ui
