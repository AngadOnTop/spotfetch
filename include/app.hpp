#pragma once

#include <string>

struct LaunchOptions {
    bool static_mode = false;
    bool compact_mode = false;
    bool no_animation = false;
    int refresh_seconds = 0;
    int top_track_count = 0;
    std::string top_track_range;
    std::string theme;
};

int run_application(int argc, char* argv[]);
