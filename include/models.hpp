#pragma once

#include <chrono>
#include <string>
#include <vector>

enum class RepeatMode {
    Off,
    Context,
    Track
};

enum class NotificationType {
    Info,
    Success,
    Warning,
    Error
};

struct Track {
    std::string id;
    std::string uri;
    std::string name;
    std::string artist;
    std::string album;
    int duration_seconds = 0;
    std::string album_art_url;
};

struct UserProfile {
    std::string display_name;
    std::string id;
    int followers = 0;
};

struct Device {
    std::string id;
    std::string name;
    std::string type;
    int volume_percent = 0;
    bool is_active = false;
    bool is_private_session = false;
    bool is_restricted = false;
};

struct PlaybackState {
    Track track;
    Device device;
    int progress_seconds = 0;
    bool is_playing = false;
    bool shuffle_enabled = false;
    RepeatMode repeat_mode = RepeatMode::Off;
    bool has_active_playback = false;
};

struct AppState {
    UserProfile profile;
    PlaybackState playback;
    std::vector<Track> top_tracks;
    std::vector<Device> devices;

    int animation_frame = 0;

    bool loading = false;
    bool running = true;

    // Set when an API refresh fails for transport reasons. The
    // dashboard keeps running and mutes anything it can no longer
    // vouch for, notably the locally-ticked progress bar.
    bool offline = false;
    std::chrono::steady_clock::time_point
        last_successful_refresh{};

    bool help_visible = false;
    bool device_picker_visible = false;
    int device_picker_selection = 0;

    // Search overlay. The query is edited directly by the UI
    // thread; results are filled in by the worker.
    bool search_visible = false;
    bool searching = false;
    std::string search_query;
    std::vector<Track> search_results;
    int search_selection = 0;

    std::string notification;
    NotificationType notification_type = NotificationType::Info;
    std::chrono::steady_clock::time_point notification_time{};
};
