// Copyright (c) 2026 Andrea Ballestrazzi
// SPDX-License-Identifier: MIT

// C++ STL
#include <format>
#include <iostream>
#include <memory>
#include <string>

// Third-party
#include <verso/verso.hpp>

// Engine
#include <rendering/colors.hpp>
#include <rendering/theming/theme-factories.hpp>
#ifdef _WIN32
#include <platform/win32/windows.hpp>
#endif // _WIN32
#include <application/application.hpp>

// Astali
#include "astali-version.hpp"

namespace astali {

namespace {
constexpr std::string_view ASTALI_APP_WINDOW_TITLE{"Astali"};

// Retrieves the window title, whether the app is a pre-release version or not (if it's a
// pre-release, the title has the version along side the app name).
std::string get_window_title() {
    if constexpr (ASTALI_VERSION.prerelease_data().has_value()) {
        // Means the application is a pre-release build. In this case, we
        // add the version directly in the app title.
        return std::format("{} - v{}", ASTALI_APP_WINDOW_TITLE, verso::to_string(ASTALI_VERSION));
    } else {
        // Otherwise, only return the app name (stable build).
        return std::string{ASTALI_APP_WINDOW_TITLE};
    }
}
} // namespace

int common_main() noexcept {
    namespace ea = tca::engine::application;
    namespace theming = tca::engine::theming;
    namespace rendering = tca::engine::rendering;

    try {
        // Let's create an engine app instance with the main Astali color theme.
        auto applicationInstance = ea::application_factory::create_minimal_graphics_application();
        applicationInstance->set_app_name(get_window_title());
        applicationInstance->set_company_name("WinterWind33");
        applicationInstance->set_theme(
            theming::theme_from_accent_color(rendering::rgb(139, 124, 246)));
        applicationInstance->set_logic(std::make_unique<ea::application_logic_base>());

        applicationInstance->run();
    } catch (const std::exception& exc) {
        std::cerr << "[FATAL] Exception thrown: " << exc.what() << '\n';
        return 1;
    }

    return 0;
}

} // namespace astali

#ifdef _WIN32
int APIENTRY WinMain([[maybe_unused]] const HINSTANCE inst, const HINSTANCE,
                     [[maybe_unused]] LPSTR cmdLine, [[maybe_unused]] int showMode) {
    return astali::common_main();
}
#else  // _WIN32
int main([[maybe_unused]] int argc, [[maybe_unused]] char* argv[]) {
    // TODO: Add support for Linux and macOs windowing system.
    // Windows-only for now.
    return astali::common_main();
}
#endif // _WIN32
