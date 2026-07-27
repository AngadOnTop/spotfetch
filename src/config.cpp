#include "config.hpp"

#include "theme.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

std::filesystem::path get_config_dir() {
    const char* home = std::getenv("HOME");

    if (home == nullptr) {
        throw std::runtime_error(
            "Could not locate the home directory"
        );
    }

    return std::filesystem::path(home)
        / ".config"
        / "spotfetch";
}

int clamp_int(
    int value,
    int min_value,
    int max_value,
    int fallback
) {
    if (value < min_value || value > max_value) {
        return fallback;
    }

    return value;
}

} // namespace

std::filesystem::path config_path() {
    return get_config_dir() / "config.json";
}

Config load_config() {
    Config config{};

    const std::filesystem::path path =
        config_path();

    if (!std::filesystem::exists(path)) {
        return config;
    }

    std::ifstream file(path);

    if (!file) {
        std::cerr
            << "Warning: could not open config file, "
            << "using defaults\n";

        return config;
    }

    try {
        nlohmann::json data;
        file >> data;

        if (data.contains("theme") && data["theme"].is_string()) {
            const std::string theme =
                data["theme"].get<std::string>();

            if (is_known_theme(theme)) {
                config.theme = theme;
            }
        }

        if (data.contains("animation") && data["animation"].is_boolean()) {
            config.animation = data["animation"].get<bool>();
        }

        if (
            data.contains("animation_interval_ms") &&
            data["animation_interval_ms"].is_number_integer()
        ) {
            config.animation_interval_ms = clamp_int(
                data["animation_interval_ms"].get<int>(),
                50,
                1000,
                config.animation_interval_ms
            );
        }

        if (
            data.contains("playback_refresh_seconds") &&
            data["playback_refresh_seconds"].is_number_integer()
        ) {
            config.playback_refresh_seconds = clamp_int(
                data["playback_refresh_seconds"].get<int>(),
                2,
                60,
                config.playback_refresh_seconds
            );
        }

        if (
            data.contains("top_track_count") &&
            data["top_track_count"].is_number_integer()
        ) {
            config.top_track_count = clamp_int(
                data["top_track_count"].get<int>(),
                1,
                50,
                config.top_track_count
            );
        }

        if (
            data.contains("top_track_range") &&
            data["top_track_range"].is_string()
        ) {
            const std::string range =
                data["top_track_range"].get<std::string>();

            if (
                range == "short_term" ||
                range == "medium_term" ||
                range == "long_term"
            ) {
                config.top_track_range = range;
            }
        }

        if (data.contains("layout") && data["layout"].is_string()) {
            const std::string layout =
                data["layout"].get<std::string>();

            if (
                layout == "default" ||
                layout == "compact" ||
                layout == "minimal"
            ) {
                config.layout = layout;
            }
        }

        if (data.contains("controls") && data["controls"].is_boolean()) {
            config.controls = data["controls"].get<bool>();
        }

        if (
            data.contains("show_account") &&
            data["show_account"].is_boolean()
        ) {
            config.show_account = data["show_account"].get<bool>();
        }

        if (
            data.contains("show_device") &&
            data["show_device"].is_boolean()
        ) {
            config.show_device = data["show_device"].get<bool>();
        }

        if (
            data.contains("show_top_tracks") &&
            data["show_top_tracks"].is_boolean()
        ) {
            config.show_top_tracks =
                data["show_top_tracks"].get<bool>();
        }

        if (
            data.contains("show_album_art") &&
            data["show_album_art"].is_boolean()
        ) {
            config.show_album_art =
                data["show_album_art"].get<bool>();
        }
    } catch (const nlohmann::json::exception& error) {
        std::cerr
            << "Warning: invalid config file ("
            << error.what()
            << "), using defaults\n";
    }

    return config;
}

void save_default_config() {
    const std::filesystem::path path =
        config_path();

    std::filesystem::create_directories(
        path.parent_path()
    );

    const nlohmann::json data{
        {"theme", "spotify"},
        {"animation", true},
        {"animation_interval_ms", 120},
        {"playback_refresh_seconds", 5},
        {"top_track_count", 5},
        {"top_track_range", "medium_term"},
        {"layout", "default"},
        {"controls", true},
        {"show_account", true},
        {"show_device", true},
        {"show_top_tracks", true},
        {"show_album_art", false}
    };

    std::ofstream file(path, std::ios::trunc);

    if (!file) {
        throw std::runtime_error(
            "Failed to write config file"
        );
    }

    file << data.dump(2);
    file << '\n';
}

void ensure_config_exists() {
    try {
        if (std::filesystem::exists(config_path())) {
            return;
        }

        save_default_config();
    } catch (const std::exception&) {
        // A missing config is never fatal; defaults still apply.
    }
}

ConfigReport validate_config() {
    ConfigReport report{};

    const std::filesystem::path path = config_path();

    report.file_exists =
        std::filesystem::exists(path);

    if (!report.file_exists) {
        return report;
    }

    std::ifstream file(path);

    if (!file) {
        report.problems.push_back(
            "config file could not be opened"
        );

        return report;
    }

    nlohmann::json data;

    try {
        file >> data;
    } catch (const nlohmann::json::exception& error) {
        report.problems.push_back(
            std::string("not valid JSON: ") + error.what()
        );

        return report;
    }

    report.parsed = true;

    if (!data.is_object()) {
        report.problems.push_back(
            "top level value must be a JSON object"
        );

        return report;
    }

    const std::vector<std::string> known_keys{
        "theme",
        "animation",
        "animation_interval_ms",
        "playback_refresh_seconds",
        "top_track_count",
        "top_track_range",
        "layout",
        "controls",
        "show_account",
        "show_device",
        "show_top_tracks",
        "show_album_art"
    };

    for (const auto& entry : data.items()) {
        const bool known =
            std::find(
                known_keys.begin(),
                known_keys.end(),
                entry.key()
            ) != known_keys.end();

        if (!known) {
            report.problems.push_back(
                "unknown key \"" + entry.key() +
                "\" (ignored)"
            );
        }
    }

    auto check_int = [&](
        const std::string& key,
        int min_value,
        int max_value
    ) {
        if (!data.contains(key)) {
            return;
        }

        if (!data[key].is_number_integer()) {
            report.problems.push_back(
                "\"" + key + "\" must be an integer"
            );

            return;
        }

        const int value = data[key].get<int>();

        if (value < min_value || value > max_value) {
            report.problems.push_back(
                "\"" + key + "\" is outside " +
                std::to_string(min_value) + "-" +
                std::to_string(max_value) +
                " and will fall back to the default"
            );
        }
    };

    auto check_bool = [&](const std::string& key) {
        if (data.contains(key) && !data[key].is_boolean()) {
            report.problems.push_back(
                "\"" + key + "\" must be true or false"
            );
        }
    };

    auto check_enum = [&](
        const std::string& key,
        const std::vector<std::string>& allowed
    ) {
        if (!data.contains(key)) {
            return;
        }

        if (!data[key].is_string()) {
            report.problems.push_back(
                "\"" + key + "\" must be a string"
            );

            return;
        }

        const std::string value =
            data[key].get<std::string>();

        const bool valid =
            std::find(
                allowed.begin(),
                allowed.end(),
                value
            ) != allowed.end();

        if (!valid) {
            report.problems.push_back(
                "\"" + key + "\" value \"" + value +
                "\" is not recognised"
            );
        }
    };

    check_int("animation_interval_ms", 50, 1000);
    check_int("playback_refresh_seconds", 2, 60);
    check_int("top_track_count", 1, 50);

    check_bool("animation");
    check_bool("controls");
    check_bool("show_account");
    check_bool("show_device");
    check_bool("show_top_tracks");
    check_bool("show_album_art");

    check_enum("theme", theme_names());

    check_enum(
        "top_track_range",
        {"short_term", "medium_term", "long_term"}
    );

    check_enum(
        "layout",
        {"default", "compact", "minimal"}
    );

    return report;
}
