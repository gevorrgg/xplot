/// @file main.cpp
/// @brief Entry point: runs the application and reports fatal errors.

#include "app/Application.hpp"
#include "platform/ErrorDialog.hpp"

#include <cstdlib>
#include <exception>

int main() {
    try {
        gc::Application app;
        return app.run();
    } catch (const std::exception& error) {
        gc::platform::show_fatal_error(error.what());
        return EXIT_FAILURE;
    }
}
