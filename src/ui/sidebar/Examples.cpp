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

constexpr std::array<std::string_view, 11> examples{
    "sin(x)",   "x^2 - 2",  "1/x",       "sqrt(abs(x))",       "e^(-x^2)",      "tan(x)",
    "x^3 - 3x", "floor(x)", "a sin(bx)", "(cos(3t), sin(2t))", "x^2 + y^2 = 4",
};

}  // namespace

void draw_examples(plot::GraphList& graphs) {
    Text("Examples").bold();

    const Style math_font = Style().font(ui::fonts().math_small);
    FlowRow row;
    for (const std::string_view example : examples) {
        const std::string label = math::to_pretty_math(example);
        row.place_next_button(label);
        if (Button(label).id(example)) graphs.add(std::string(example));
    }
}

}  // namespace gc::ui
