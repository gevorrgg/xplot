#include "ui/widgets/Context.hpp"

namespace gc::ui {
namespace {

Context g_context;

}  // namespace

void set_context(const Context& context) {
    g_context = context;
}

const Context& context() { return g_context; }

}  // namespace gc::ui
