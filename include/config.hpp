#pragma once

#include <filesystem>
#include <string>
#include <vector>

struct Config {
    std::string theme = "spotify";
    bool animation = true;
    int animation_interval_ms = 120;
    int playback_refresh_seconds = 5;
    int top_track_count = 5;
    std::string top_track_range = "medium_term";
    std::string layout = "default";
    bool controls = true;
    bool show_account = true;
    bool show_device = true;
    bool show_top_tracks = true;
    bool show_album_art = false;
};

struct ConfigReport {
    bool file_exists = false;
    bool parsed = false;
    std::vector<std::string> problems;
};

std::filesystem::path config_path();
Config load_config();
void save_default_config();

// Writes the default config the first time Spotfetch runs, so the
// file is there to edit without needing `config init`.
void ensure_config_exists();

// Reports unknown keys, wrong types, and out-of-range values
// without mutating anything. Backs `spotfetch config validate`.
ConfigReport validate_config();
