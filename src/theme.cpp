#include "theme.hpp"

#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace {

using ftxui::Color;

struct Rgb {
    int red;
    int green;
    int blue;
};

// Mirrors the accent colors below, for the plain-stdout paths that
// cannot ask an ftxui::Color for its components.
Rgb accent_rgb(const std::string& name) {
    if (name == "dracula") {
        return {189, 147, 249};
    }

    if (name == "nord") {
        return {136, 192, 208};
    }

    if (name == "gruvbox") {
        return {184, 187, 38};
    }

    return {30, 215, 96};
}

std::string truecolor_escape(const Rgb& rgb) {
    return
        "\033[38;2;" +
        std::to_string(rgb.red) + ";" +
        std::to_string(rgb.green) + ";" +
        std::to_string(rgb.blue) + "m";
}

Theme spotify_theme() {
    Theme theme{};

    theme.name = "spotify";
    theme.accent = Color::RGB(30, 215, 96);
    theme.foreground = Color::RGB(235, 235, 235);
    theme.muted = Color::RGB(128, 128, 128);
    theme.success = Color::RGB(30, 215, 96);
    theme.warning = Color::RGB(230, 180, 80);
    theme.error = Color::RGB(226, 96, 96);
    theme.rule = Color::RGB(68, 68, 68);
    theme.surface = Color::RGB(22, 24, 22);

    return theme;
}

Theme mono_theme() {
    Theme theme{};

    theme.name = "mono";
    theme.accent = Color::Default;
    theme.foreground = Color::Default;
    theme.muted = Color::GrayDark;
    theme.success = Color::Default;
    theme.warning = Color::Default;
    theme.error = Color::Default;
    theme.rule = Color::GrayDark;
    theme.surface = Color::Default;

    return theme;
}

Theme dracula_theme() {
    Theme theme{};

    theme.name = "dracula";
    theme.accent = Color::RGB(189, 147, 249);
    theme.foreground = Color::RGB(248, 248, 242);
    theme.muted = Color::RGB(98, 114, 164);
    theme.success = Color::RGB(80, 250, 123);
    theme.warning = Color::RGB(241, 250, 140);
    theme.error = Color::RGB(255, 85, 85);
    theme.rule = Color::RGB(68, 71, 90);
    theme.surface = Color::RGB(40, 42, 54);

    return theme;
}

Theme nord_theme() {
    Theme theme{};

    theme.name = "nord";
    theme.accent = Color::RGB(136, 192, 208);
    theme.foreground = Color::RGB(236, 239, 244);
    theme.muted = Color::RGB(118, 128, 144);
    theme.success = Color::RGB(163, 190, 140);
    theme.warning = Color::RGB(235, 203, 139);
    theme.error = Color::RGB(191, 97, 106);
    theme.rule = Color::RGB(76, 86, 106);
    theme.surface = Color::RGB(46, 52, 64);

    return theme;
}

Theme gruvbox_theme() {
    Theme theme{};

    theme.name = "gruvbox";
    theme.accent = Color::RGB(184, 187, 38);
    theme.foreground = Color::RGB(235, 219, 178);
    theme.muted = Color::RGB(146, 131, 116);
    theme.success = Color::RGB(184, 187, 38);
    theme.warning = Color::RGB(250, 189, 47);
    theme.error = Color::RGB(251, 73, 52);
    theme.rule = Color::RGB(80, 73, 69);
    theme.surface = Color::RGB(40, 40, 40);

    return theme;
}

} // namespace

bool color_disabled() {
    if (std::getenv("NO_COLOR") != nullptr) {
        return true;
    }

    const char* term = std::getenv("TERM");

    if (term == nullptr) {
        return false;
    }

    return
        std::strcmp(term, "dumb") == 0 ||
        std::strcmp(term, "") == 0;
}

AnsiTheme resolve_ansi_theme(const Theme& theme) {
    AnsiTheme ansi{};

    if (
        theme.name == "mono" ||
        color_disabled() ||
        isatty(STDOUT_FILENO) == 0
    ) {
        return ansi;
    }

    ansi.accent = truecolor_escape(accent_rgb(theme.name));
    ansi.muted = "\033[38;2;128;128;128m";
    ansi.bold = "\033[1m";
    ansi.reset = "\033[0m";

    return ansi;
}

std::vector<std::string> theme_names() {
    return {
        "spotify",
        "mono",
        "dracula",
        "nord",
        "gruvbox"
    };
}

bool is_known_theme(const std::string& name) {
    const std::vector<std::string> names = theme_names();

    return std::find(
        names.begin(),
        names.end(),
        name
    ) != names.end();
}

Theme resolve_theme(const std::string& name) {
    if (color_disabled()) {
        return mono_theme();
    }

    if (name == "mono") {
        return mono_theme();
    }

    if (name == "dracula") {
        return dracula_theme();
    }

    if (name == "nord") {
        return nord_theme();
    }

    if (name == "gruvbox") {
        return gruvbox_theme();
    }

    return spotify_theme();
}
