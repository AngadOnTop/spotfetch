#pragma once

#include "config.hpp"
#include "models.hpp"
#include "theme.hpp"

#include <ftxui/dom/elements.hpp>

ftxui::Element build_dashboard(
    const AppState& state,
    const Config& config,
    const Theme& theme,
    int terminal_width
);

void print_static_output(
    const AppState& state,
    const Config& config,
    const Theme& theme
);

void print_compact_output(
    const AppState& state,
    const Config& config,
    const Theme& theme
);
