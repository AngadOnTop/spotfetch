#pragma once

#include <ftxui/screen/color.hpp>

#include <string>
#include <vector>

struct Theme {
    std::string name;

    ftxui::Color accent;
    ftxui::Color foreground;
    ftxui::Color muted;
    ftxui::Color success;
    ftxui::Color warning;
    ftxui::Color error;
    ftxui::Color rule;

    // Fill behind overlays, so they read as cards floating above
    // the dashboard rather than holes cut into it.
    ftxui::Color surface;
};

// Unknown names fall back to the default theme rather than throwing.
Theme resolve_theme(
    const std::string& name
);

bool is_known_theme(
    const std::string& name
);

// Raw escape sequences for the non-TUI output paths, which write
// straight to stdout instead of going through FTXUI. Every field is
// empty when color is disabled or stdout is not a terminal.
struct AnsiTheme {
    std::string accent;
    std::string muted;
    std::string bold;
    std::string reset;
};

AnsiTheme resolve_ansi_theme(
    const Theme& theme
);

std::vector<std::string> theme_names();

// True when the terminal should not be sent color escapes at all
// (NO_COLOR is set, or TERM says the terminal cannot handle it).
bool color_disabled();
