#include "app.hpp"

#include "auth.hpp"
#include "callback_server.hpp"
#include "command_queue.hpp"
#include "config.hpp"
#include "pkce.hpp"
#include "renderer.hpp"
#include "spotify_client.hpp"
#include "theme.hpp"
#include "token_store.hpp"

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/component/screen_interactive.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace {

constexpr const char* kVersion = "0.1.0";

const std::string kRedirectUri =
    "http://127.0.0.1:8888/callback";

constexpr int kNotificationLifetimeSeconds = 3;

// Exit codes, per the documented CLI contract.
constexpr int kExitOk = 0;
constexpr int kExitFailure = 1;
constexpr int kExitUsage = 2;
constexpr int kExitAuth = 3;
constexpr int kExitConfig = 4;
constexpr int kExitNetwork = 5;

// Signals "re-run `spotfetch login`" so run_application can map it
// to the auth exit code without inspecting message strings.
class AuthExpiredError : public std::runtime_error {
public:
    explicit AuthExpiredError(const std::string& message)
        : std::runtime_error(message) {
    }
};

void print_help() {
    std::cout
        << "Spotfetch - Spotify dashboard for your terminal\n\n"
        << "Usage:\n"
        << "  spotfetch                    Launch the dashboard\n"
        << "  spotfetch login              Sign in with Spotify\n"
        << "  spotfetch logout             Remove the saved login\n"
        << "  spotfetch --static           Fetch once and exit\n"
        << "  spotfetch --compact          Compact one-shot output\n"
        << "  spotfetch --no-animation     Disable equalizer animation\n"
        << "  spotfetch --refresh <sec>    Playback refresh interval\n"
        << "  spotfetch --top <count>      Number of top tracks\n"
        << "  spotfetch --range <range>    Top track range "
        << "(short|medium|long)\n"
        << "  spotfetch --theme <name>     Color theme\n"
        << "  spotfetch config init        Write default config\n"
        << "  spotfetch config path        Show config file path\n"
        << "  spotfetch config validate    Check the config file\n"
        << "  spotfetch --version          Show the version\n"
        << "  spotfetch --help             Show this help message\n";

    std::cout
        << "\nIn the dashboard, press / to search for a track "
        << "and enter to play it, or ? for all controls.\n";

    std::cout << "\nThemes:\n  ";

    const std::vector<std::string> names = theme_names();

    for (std::size_t i = 0; i < names.size(); ++i) {
        std::cout
            << names[i]
            << (i + 1 < names.size() ? ", " : "\n");
    }
}

std::string get_client_id() {
    const char* client_id =
        std::getenv("SPOTIFY_CLIENT_ID");

    if (client_id == nullptr) {
        throw std::runtime_error(
            "SPOTIFY_CLIENT_ID is not set.\n\n"
            "Set it with:\n"
            "  export SPOTIFY_CLIENT_ID=\"your-client-id\""
        );
    }

    return client_id;
}

void open_browser(const std::string& url) {
#if defined(__APPLE__)
    const std::string command =
        "open \"" + url + "\"";
#elif defined(_WIN32)
    const std::string command =
        "start \"\" \"" + url + "\"";
#elif defined(__linux__)
    const std::string command =
        "xdg-open \"" + url + "\"";
#else
    throw std::runtime_error(
        "Opening a browser is unsupported "
        "on this operating system"
    );
#endif

    if (std::system(command.c_str()) != 0) {
        throw std::runtime_error(
            "Failed to open Spotify login page"
        );
    }
}

SpotifyTokenResponse perform_browser_login(
    const std::string& client_id
) {
    const std::string verifier =
        generate_code_verifier();

    const std::string challenge =
        generate_code_challenge(verifier);

    const std::string state =
        generate_oauth_state();

    const std::string authorization_url =
        build_authorization_url(
            client_id,
            kRedirectUri,
            challenge,
            state
        );

    std::cout << "Opening Spotify login...\n";

    open_browser(authorization_url);

    const std::string authorization_code =
        wait_for_authorization_code(8888, state);

    std::cout
        << "Authorization code received\n";

    SpotifyTokenResponse tokens =
        exchange_authorization_code(
            client_id,
            authorization_code,
            kRedirectUri,
            verifier
        );

    if (tokens.refresh_token.empty()) {
        throw std::runtime_error(
            "Spotify did not return a refresh token"
        );
    }

    save_stored_auth(
        StoredAuth{
            tokens.refresh_token
        }
    );

    return tokens;
}

SpotifyTokenResponse restore_or_create_login(
    const std::string& client_id,
    bool allow_browser_login
) {
    const std::optional<StoredAuth> stored_auth =
        load_stored_auth();

    if (!stored_auth.has_value()) {
        if (!allow_browser_login) {
            throw AuthExpiredError(
                "Not signed in.\n\n"
                "Sign in with:\n"
                "  spotfetch login"
            );
        }

        return perform_browser_login(client_id);
    }

    try {
        std::cout
            << "Restoring Spotify login...\n";

        SpotifyTokenResponse tokens =
            refresh_access_token(
                client_id,
                stored_auth->refresh_token
            );

        save_stored_auth(
            StoredAuth{
                tokens.refresh_token
            }
        );

        std::cout
            << "Spotify login restored\n";

        return tokens;
    } catch (const std::exception& error) {
        std::cerr
            << "Saved login could not be restored: "
            << error.what()
            << '\n';

        clear_stored_auth();

        if (!allow_browser_login) {
            throw;
        }

        return perform_browser_login(client_id);
    }
}

std::chrono::steady_clock::time_point
calculate_refresh_time(int expires_in) {
    const int refresh_after =
        std::max(1, expires_in - 60);

    return std::chrono::steady_clock::now() +
        std::chrono::seconds(refresh_after);
}

Config apply_launch_options(
    Config config,
    const LaunchOptions& options
) {
    if (options.no_animation) {
        config.animation = false;
    }

    if (options.refresh_seconds > 0) {
        config.playback_refresh_seconds =
            std::clamp(options.refresh_seconds, 2, 60);
    }

    if (options.top_track_count > 0) {
        config.top_track_count =
            std::clamp(options.top_track_count, 1, 50);
    }

    if (!options.top_track_range.empty()) {
        config.top_track_range =
            options.top_track_range;
    }

    if (options.compact_mode) {
        config.layout = "compact";
    }

    if (!options.theme.empty()) {
        if (is_known_theme(options.theme)) {
            config.theme = options.theme;
        } else {
            std::cerr
                << "Warning: unknown theme '"
                << options.theme
                << "', using '"
                << config.theme
                << "'\n";
        }
    }

    return config;
}

std::string map_time_range(const std::string& range) {
    if (range == "short") {
        return "short_term";
    }

    if (range == "medium") {
        return "medium_term";
    }

    if (range == "long") {
        return "long_term";
    }

    return range;
}

AppState fetch_initial_state(
    SpotifyClient& spotify,
    const Config& config
) {
    AppState state{};

    state.profile = spotify.get_profile();

    state.top_tracks = spotify.get_top_tracks(
        static_cast<std::size_t>(config.top_track_count),
        config.top_track_range
    );

    state.playback =
        spotify.get_playback_state();

    return state;
}

void set_notification(
    AppState& state,
    const std::string& message,
    NotificationType type
) {
    state.notification = message;
    state.notification_type = type;
    state.notification_time =
        std::chrono::steady_clock::now();
}

void clear_expired_notification(AppState& state) {
    if (state.notification.empty()) {
        return;
    }

    const auto elapsed =
        std::chrono::steady_clock::now() -
        state.notification_time;

    if (
        elapsed >
        std::chrono::seconds(
            kNotificationLifetimeSeconds
        )
    ) {
        state.notification.clear();
    }
}

// Backspace must remove a whole character, not one byte, or a
// multi-byte glyph leaves invalid UTF-8 behind.
void pop_utf8_character(std::string& value) {
    while (!value.empty()) {
        const auto byte =
            static_cast<unsigned char>(value.back());

        value.pop_back();

        // Continuation bytes are 10xxxxxx; stop once the leading
        // byte of the character has been removed.
        if ((byte & 0xC0) != 0x80) {
            return;
        }
    }
}

RepeatMode cycle_repeat_mode(RepeatMode current) {
    switch (current) {
    case RepeatMode::Off:
        return RepeatMode::Context;
    case RepeatMode::Context:
        return RepeatMode::Track;
    case RepeatMode::Track:
    default:
        return RepeatMode::Off;
    }
}

std::string repeat_mode_name(RepeatMode mode) {
    switch (mode) {
    case RepeatMode::Context:
        return "CONTEXT";
    case RepeatMode::Track:
        return "TRACK";
    case RepeatMode::Off:
    default:
        return "OFF";
    }
}

void run_login_command(const std::string& client_id) {
    clear_stored_auth();
    perform_browser_login(client_id);

    std::cout
        << "Spotify login saved successfully\n";
}

void run_logout_command() {
    clear_stored_auth();

    std::cout
        << "Spotify login removed\n";
}

void run_one_shot_output(
    const std::string& client_id,
    Config config,
    bool compact
) {
    SpotifyTokenResponse tokens =
        restore_or_create_login(client_id, false);

    SpotifyClient spotify(tokens.access_token);

    const AppState state =
        fetch_initial_state(spotify, config);

    const Theme theme = resolve_theme(config.theme);

    if (compact) {
        print_compact_output(state, config, theme);
    } else {
        print_static_output(state, config, theme);
    }
}

void run_dashboard(
    const std::string& client_id,
    Config config
) {
    using namespace ftxui;

    const Theme theme = resolve_theme(config.theme);

    SpotifyTokenResponse tokens =
        restore_or_create_login(client_id, true);

    SpotifyClient spotify(tokens.access_token);

    auto token_refresh_time =
        calculate_refresh_time(tokens.expires_in);

    AppState state =
        fetch_initial_state(spotify, config);

    state.last_successful_refresh =
        std::chrono::steady_clock::now();

    std::mutex state_mutex;
    CommandQueue command_queue;
    std::atomic<bool> running{true};

    std::exception_ptr worker_exception;

    // Set when Spotify rejects the saved credentials outright.
    // Handled after the terminal is restored, like worker
    // exceptions, so the message is not swallowed by the TUI.
    std::atomic<bool> auth_expired{false};

    auto screen =
        ScreenInteractive::Fullscreen();

    Component dashboard =
        Renderer([&] {
            std::scoped_lock lock(state_mutex);

            clear_expired_notification(state);

            return build_dashboard(
                state,
                config,
                theme,
                screen.dimx()
            );
        });

    auto enqueue_command =
        [&](PlayerCommand command) {
            command_queue.push(std::move(command));
        };

    dashboard = CatchEvent(
        dashboard,
        [&](Event event) {
            // The search overlay swallows every key: it is a text
            // field, so player shortcuts must not fire while the
            // user is typing a track name.
            if (state.search_visible) {
                if (event == Event::Escape) {
                    std::scoped_lock lock(state_mutex);

                    state.search_visible = false;
                    state.search_query.clear();
                    state.search_results.clear();
                    state.search_selection = 0;

                    return true;
                }

                if (event == Event::ArrowUp) {
                    std::scoped_lock lock(state_mutex);

                    state.search_selection =
                        std::max(
                            0,
                            state.search_selection - 1
                        );

                    return true;
                }

                if (event == Event::ArrowDown) {
                    std::scoped_lock lock(state_mutex);

                    if (!state.search_results.empty()) {
                        state.search_selection =
                            std::min(
                                static_cast<int>(
                                    state.search_results.size()
                                ) - 1,
                                state.search_selection + 1
                            );
                    }

                    return true;
                }

                if (
                    event == Event::Backspace ||
                    event == Event::Delete
                ) {
                    std::scoped_lock lock(state_mutex);

                    if (!state.search_query.empty()) {
                        pop_utf8_character(
                            state.search_query
                        );
                    }

                    return true;
                }

                if (
                    event == Event::Return ||
                    event == Event::Character('\n')
                ) {
                    std::optional<PlayerCommand> command;

                    {
                        std::scoped_lock lock(state_mutex);

                        // Enter searches first, then plays the
                        // highlighted result on a second press.
                        if (state.search_results.empty()) {
                            if (
                                !state.search_query.empty() &&
                                !state.searching
                            ) {
                                state.searching = true;

                                command = PlayerCommand{
                                    PlayerCommandType::Search,
                                    0,
                                    state.search_query
                                };
                            }
                        } else if (
                            state.search_selection >= 0 &&
                            state.search_selection <
                                static_cast<int>(
                                    state.search_results.size()
                                )
                        ) {
                            command = PlayerCommand{
                                PlayerCommandType::PlayTrack,
                                0,
                                state.search_results[
                                    static_cast<std::size_t>(
                                        state.search_selection
                                    )
                                ].uri
                            };

                            state.search_visible = false;
                            state.search_query.clear();
                            state.search_results.clear();
                            state.search_selection = 0;
                        }
                    }

                    if (command.has_value()) {
                        command_queue.push(
                            std::move(*command)
                        );
                    }

                    return true;
                }

                if (event.is_character()) {
                    std::scoped_lock lock(state_mutex);

                    // Editing the query invalidates the results
                    // shown for the previous one.
                    state.search_query += event.character();
                    state.search_results.clear();
                    state.search_selection = 0;

                    return true;
                }

                return true;
            }

            if (state.help_visible) {
                if (
                    event == Event::Character('?') ||
                    event == Event::Escape
                ) {
                    std::scoped_lock lock(state_mutex);
                    state.help_visible = false;
                    return true;
                }

                return true;
            }

            if (state.device_picker_visible) {
                if (event == Event::Escape) {
                    std::scoped_lock lock(state_mutex);
                    state.device_picker_visible = false;
                    return true;
                }

                if (event == Event::ArrowUp) {
                    std::scoped_lock lock(state_mutex);

                    if (!state.devices.empty()) {
                        state.device_picker_selection =
                            std::max(
                                0,
                                state.device_picker_selection - 1
                            );
                    }

                    return true;
                }

                if (event == Event::ArrowDown) {
                    std::scoped_lock lock(state_mutex);

                    if (!state.devices.empty()) {
                        state.device_picker_selection =
                            std::min(
                                static_cast<int>(
                                    state.devices.size()
                                ) - 1,
                                state.device_picker_selection + 1
                            );
                    }

                    return true;
                }

                if (
                    event == Event::Return ||
                    event == Event::Character('\n')
                ) {
                    std::scoped_lock lock(state_mutex);

                    if (
                        !state.devices.empty() &&
                        state.device_picker_selection >= 0 &&
                        state.device_picker_selection <
                            static_cast<int>(
                                state.devices.size()
                            )
                    ) {
                        const std::string device_id =
                            state.devices[
                                static_cast<std::size_t>(
                                    state.device_picker_selection
                                )
                            ].id;

                        enqueue_command(
                            PlayerCommand{
                                PlayerCommandType::TransferDevice,
                                0,
                                device_id
                            }
                        );

                        state.device_picker_visible = false;
                    }

                    return true;
                }

                return true;
            }

            if (
                event == Event::Character('q') ||
                event == Event::Character('Q') ||
                event == Event::Escape
            ) {
                running = false;
                command_queue.wake_all();
                screen.ExitLoopClosure()();
                return true;
            }

            if (event == Event::Character('?')) {
                std::scoped_lock lock(state_mutex);
                state.help_visible = true;
                return true;
            }

            if (event == Event::Character('/')) {
                std::scoped_lock lock(state_mutex);

                state.search_visible = true;
                state.searching = false;
                state.search_query.clear();
                state.search_results.clear();
                state.search_selection = 0;

                return true;
            }

            if (!config.controls) {
                return false;
            }

            if (event == Event::Character(' ')) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::TogglePlayback
                    }
                );

                return true;
            }

            if (
                event == Event::Character('n') ||
                event == Event::Character('N')
            ) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::Next
                    }
                );

                return true;
            }

            if (
                event == Event::Character('b') ||
                event == Event::Character('B')
            ) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::Previous
                    }
                );

                return true;
            }

            if (event == Event::ArrowLeft) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::SeekRelative,
                        -10
                    }
                );

                return true;
            }

            if (event == Event::ArrowRight) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::SeekRelative,
                        10
                    }
                );

                return true;
            }

            if (
                event == Event::Character('+') ||
                event == Event::Character('=')
            ) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::SetVolume,
                        5
                    }
                );

                return true;
            }

            if (event == Event::Character('-')) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::SetVolume,
                        -5
                    }
                );

                return true;
            }

            if (
                event == Event::Character('s') ||
                event == Event::Character('S')
            ) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::ToggleShuffle
                    }
                );

                return true;
            }

            if (
                event == Event::Character('r') ||
                event == Event::Character('R')
            ) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::CycleRepeat
                    }
                );

                return true;
            }

            if (
                event == Event::Character('d') ||
                event == Event::Character('D')
            ) {
                enqueue_command(
                    PlayerCommand{
                        PlayerCommandType::TransferDevice
                    }
                );

                return true;
            }

            if (
                event == Event::Custom &&
                !running
            ) {
                screen.ExitLoopClosure()();
                return true;
            }

            return false;
        }
    );

    std::thread worker([&] {
        using clock = std::chrono::steady_clock;

        const auto animation_interval =
            std::chrono::milliseconds(
                config.animation_interval_ms
            );

        const auto progress_interval =
            std::chrono::seconds(1);

        const auto api_refresh_interval =
            std::chrono::seconds(
                config.playback_refresh_seconds
            );

        auto next_animation = clock::now();
        auto next_progress = clock::now();
        auto next_api_refresh = clock::now();

        auto refresh_token_now = [&] {
            tokens = refresh_access_token(
                client_id,
                tokens.refresh_token
            );

            spotify.set_access_token(
                tokens.access_token
            );

            save_stored_auth(
                StoredAuth{tokens.refresh_token}
            );

            token_refresh_time =
                calculate_refresh_time(
                    tokens.expires_in
                );
        };

        try {
            while (running) {
                const auto now = clock::now();

                if (now >= next_animation) {
                    {
                        std::scoped_lock lock(state_mutex);

                        const bool equalizer_running =
                            config.animation &&
                            state.playback.has_active_playback &&
                            state.playback.is_playing;

                        // The spinner needs frames too, even when
                        // playback itself is stopped.
                        if (equalizer_running || state.loading) {
                            state.animation_frame++;
                        }
                    }

                    next_animation =
                        now + animation_interval;
                }

                if (now >= next_progress) {
                    {
                        std::scoped_lock lock(state_mutex);

                        if (
                            state.playback.is_playing &&
                            state.playback.has_active_playback &&
                            state.playback.progress_seconds <
                                state.playback.track.duration_seconds
                        ) {
                            state.playback.progress_seconds++;
                        }
                    }

                    next_progress =
                        now + progress_interval;
                }

                if (now >= next_api_refresh) {
                    // A refresh failure must never tear the
                    // dashboard down: mark the state degraded,
                    // back off, and try again on the next tick.
                    auto backoff = api_refresh_interval;

                    try {
                        if (now >= token_refresh_time) {
                            refresh_token_now();
                        }

                        PlaybackState playback =
                            spotify.get_playback_state();

                        std::scoped_lock lock(state_mutex);

                        state.playback = std::move(playback);
                        state.offline = false;
                        state.last_successful_refresh =
                            clock::now();
                    } catch (const SpotifyAuthError&) {
                        // The access token may simply have
                        // aged out early; one forced refresh
                        // decides whether this is fatal.
                        try {
                            refresh_token_now();

                            PlaybackState playback =
                                spotify.get_playback_state();

                            std::scoped_lock lock(state_mutex);

                            state.playback =
                                std::move(playback);

                            state.offline = false;
                            state.last_successful_refresh =
                                clock::now();
                        } catch (const std::exception&) {
                            auth_expired = true;
                            running = false;
                            command_queue.wake_all();
                            screen.PostEvent(Event::Custom);
                            break;
                        }
                    } catch (
                        const SpotifyRateLimitError& error
                    ) {
                        backoff = std::chrono::seconds(
                            error.retry_after_seconds()
                        );

                        std::scoped_lock lock(state_mutex);

                        set_notification(
                            state,
                            "Rate limited by Spotify, "
                            "slowing down",
                            NotificationType::Warning
                        );
                    } catch (const std::exception&) {
                        std::scoped_lock lock(state_mutex);
                        state.offline = true;
                    }

                    next_api_refresh = clock::now() + backoff;
                }

                auto command =
                    command_queue.try_pop();

                if (command.has_value()) {
                    {
                        std::scoped_lock lock(state_mutex);
                        state.loading = true;
                    }

                    screen.PostEvent(Event::Custom);

                    try {
                        switch (command->type) {
                        case PlayerCommandType::TogglePlayback: {
                            bool should_pause = false;

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                should_pause =
                                    state.playback.is_playing;
                            }

                            if (should_pause) {
                                spotify.pause();

                                {
                                    std::scoped_lock lock(
                                        state_mutex
                                    );

                                    state.playback.is_playing =
                                        false;

                                    set_notification(
                                        state,
                                        "Playback paused",
                                        NotificationType::Success
                                    );
                                }
                            } else {
                                spotify.resume();

                                {
                                    std::scoped_lock lock(
                                        state_mutex
                                    );

                                    state.playback.is_playing =
                                        true;

                                    set_notification(
                                        state,
                                        "Playback resumed",
                                        NotificationType::Success
                                    );
                                }
                            }

                            break;
                        }

                        case PlayerCommandType::Next:
                            spotify.next_track();

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                set_notification(
                                    state,
                                    "Skipped to next track",
                                    NotificationType::Success
                                );
                            }

                            break;

                        case PlayerCommandType::Previous:
                            spotify.previous_track();

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                set_notification(
                                    state,
                                    "Skipped to previous track",
                                    NotificationType::Success
                                );
                            }

                            break;

                        case PlayerCommandType::SeekRelative: {
                            int new_position = 0;

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                new_position =
                                    state.playback
                                        .progress_seconds +
                                    command->value;
                            }

                            spotify.seek(new_position);

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                state.playback.progress_seconds =
                                    std::max(0, new_position);

                                set_notification(
                                    state,
                                    "Seeked playback",
                                    NotificationType::Success
                                );
                            }

                            break;
                        }

                        case PlayerCommandType::SetVolume: {
                            int new_volume = 0;

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                new_volume =
                                    state.playback
                                        .device.volume_percent +
                                    command->value;
                            }

                            new_volume =
                                std::clamp(new_volume, 0, 100);

                            spotify.set_volume(new_volume);

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                state.playback
                                    .device.volume_percent =
                                    new_volume;

                                set_notification(
                                    state,
                                    "Volume set to " +
                                        std::to_string(
                                            new_volume
                                        ) +
                                        "%",
                                    NotificationType::Success
                                );
                            }

                            break;
                        }

                        case PlayerCommandType::ToggleShuffle: {
                            bool new_shuffle = false;

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                new_shuffle =
                                    !state.playback
                                        .shuffle_enabled;
                            }

                            spotify.set_shuffle(new_shuffle);

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                state.playback.shuffle_enabled =
                                    new_shuffle;

                                set_notification(
                                    state,
                                    new_shuffle
                                        ? "Shuffle enabled"
                                        : "Shuffle disabled",
                                    NotificationType::Success
                                );
                            }

                            break;
                        }

                        case PlayerCommandType::CycleRepeat: {
                            RepeatMode new_mode =
                                RepeatMode::Off;

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                new_mode = cycle_repeat_mode(
                                    state.playback.repeat_mode
                                );
                            }

                            spotify.set_repeat_mode(new_mode);

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                state.playback.repeat_mode =
                                    new_mode;

                                set_notification(
                                    state,
                                    "Repeat: " +
                                        repeat_mode_name(new_mode),
                                    NotificationType::Success
                                );
                            }

                            break;
                        }

                        case PlayerCommandType::TransferDevice:
                            if (command->text.empty()) {
                                std::vector<Device> devices =
                                    spotify.get_devices();

                                {
                                    std::scoped_lock lock(
                                        state_mutex
                                    );

                                    state.devices =
                                        std::move(devices);

                                    state.device_picker_selection =
                                        0;

                                    state.device_picker_visible =
                                        true;

                                    if (state.devices.empty()) {
                                        set_notification(
                                            state,
                                            "No available devices",
                                            NotificationType::Warning
                                        );
                                    }
                                }
                            } else {
                                spotify.transfer_playback(
                                    command->text
                                );

                                {
                                    std::scoped_lock lock(
                                        state_mutex
                                    );

                                    set_notification(
                                        state,
                                        "Playback transferred",
                                        NotificationType::Success
                                    );
                                }
                            }

                            break;

                        case PlayerCommandType::Search: {
                            std::vector<Track> results =
                                spotify.search_tracks(
                                    command->text,
                                    10
                                );

                            std::scoped_lock lock(
                                state_mutex
                            );

                            state.searching = false;

                            // Drop stale results if the user kept
                            // typing while the request was in
                            // flight.
                            if (
                                state.search_visible &&
                                state.search_query ==
                                    command->text
                            ) {
                                state.search_results =
                                    std::move(results);

                                state.search_selection = 0;

                                if (
                                    state.search_results.empty()
                                ) {
                                    set_notification(
                                        state,
                                        "No tracks found",
                                        NotificationType::Warning
                                    );
                                }
                            }

                            break;
                        }

                        case PlayerCommandType::PlayTrack:
                            spotify.play_track(command->text);

                            {
                                std::scoped_lock lock(
                                    state_mutex
                                );

                                state.playback.is_playing =
                                    true;

                                set_notification(
                                    state,
                                    "Starting playback",
                                    NotificationType::Success
                                );
                            }

                            break;
                        }
                    } catch (const HttpTransportError&) {
                        std::scoped_lock lock(state_mutex);

                        state.offline = true;

                        set_notification(
                            state,
                            "Unable to reach Spotify",
                            NotificationType::Error
                        );
                    } catch (
                        const SpotifyRateLimitError&
                    ) {
                        std::scoped_lock lock(state_mutex);

                        set_notification(
                            state,
                            "Rate limited by Spotify, "
                            "try again shortly",
                            NotificationType::Warning
                        );
                    } catch (const std::exception& error) {
                        std::scoped_lock lock(state_mutex);

                        set_notification(
                            state,
                            error.what(),
                            NotificationType::Error
                        );
                    }

                    try {
                        PlaybackState playback =
                            spotify.get_playback_state();

                        {
                            std::scoped_lock lock(state_mutex);
                            state.playback =
                                std::move(playback);
                        }
                    } catch (...) {
                        // Keep optimistic UI if refresh fails.
                    }

                    {
                        std::scoped_lock lock(state_mutex);

                        state.loading = false;

                        // Covers the failure paths above, so a
                        // failed search cannot leave the overlay
                        // stuck showing "searching…".
                        state.searching = false;
                    }
                }

                screen.PostEvent(Event::Custom);

                std::this_thread::sleep_for(
                    std::chrono::milliseconds(50)
                );
            }
        } catch (...) {
            worker_exception =
                std::current_exception();

            running = false;
            command_queue.wake_all();

            screen.PostEvent(Event::Custom);
        }
    });

    screen.Loop(dashboard);

    running = false;
    command_queue.wake_all();

    if (worker.joinable()) {
        worker.join();
    }

    if (worker_exception != nullptr) {
        std::rethrow_exception(worker_exception);
    }

    if (auth_expired) {
        clear_stored_auth();

        throw AuthExpiredError(
            "Your Spotify login expired.\n\n"
            "Sign in again with:\n"
            "  spotfetch login"
        );
    }
}

LaunchOptions parse_launch_options(
    int argc,
    char* argv[]
) {
    LaunchOptions options{};

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "--static") {
            options.static_mode = true;
        } else if (arg == "--compact") {
            options.compact_mode = true;
        } else if (arg == "--no-animation") {
            options.no_animation = true;
        } else if (arg == "--refresh") {
            if (i + 1 >= argc) {
                throw std::runtime_error(
                    "--refresh requires a value"
                );
            }

            options.refresh_seconds =
                std::stoi(argv[++i]);
        } else if (arg == "--top") {
            if (i + 1 >= argc) {
                throw std::runtime_error(
                    "--top requires a value"
                );
            }

            options.top_track_count =
                std::stoi(argv[++i]);
        } else if (arg == "--range") {
            if (i + 1 >= argc) {
                throw std::runtime_error(
                    "--range requires a value"
                );
            }

            options.top_track_range =
                map_time_range(argv[++i]);
        } else if (arg == "--theme") {
            if (i + 1 >= argc) {
                throw std::runtime_error(
                    "--theme requires a value"
                );
            }

            options.theme = argv[++i];
        } else {
            throw std::runtime_error(
                "Unknown argument: " + arg
            );
        }
    }

    return options;
}

} // namespace

int run_application(int argc, char* argv[]) {
    try {
        if (argc < 2) {
            const std::string client_id =
                get_client_id();

            ensure_config_exists();

            Config config =
                apply_launch_options(
                    load_config(),
                    LaunchOptions{}
                );

            run_dashboard(client_id, config);

            return kExitOk;
        }

        const std::string command = argv[1];

        if (
            command == "--help" ||
            command == "-h" ||
            command == "help"
        ) {
            print_help();
            return kExitOk;
        }

        if (
            command == "--version" ||
            command == "-v" ||
            command == "version"
        ) {
            std::cout
                << "spotfetch "
                << kVersion
                << '\n';

            return kExitOk;
        }

        if (command == "logout") {
            run_logout_command();
            return kExitOk;
        }

        if (command == "config") {
            if (argc < 3) {
                throw std::runtime_error(
                    "Missing config subcommand"
                );
            }

            const std::string subcommand = argv[2];

            if (subcommand == "init") {
                save_default_config();

                std::cout
                    << "Wrote default config to "
                    << config_path().string()
                    << '\n';

                return kExitOk;
            }

            if (subcommand == "path") {
                std::cout
                    << config_path().string()
                    << '\n';

                return kExitOk;
            }

            if (subcommand == "validate") {
                const ConfigReport report =
                    validate_config();

                if (!report.file_exists) {
                    std::cout
                        << "No config file at "
                        << config_path().string()
                        << " — built-in defaults apply\n";

                    return kExitOk;
                }

                if (report.problems.empty()) {
                    std::cout
                        << "Config at "
                        << config_path().string()
                        << " is valid\n";

                    return kExitOk;
                }

                std::cerr
                    << "Problems in "
                    << config_path().string()
                    << ":\n";

                for (
                    const std::string& problem :
                    report.problems
                ) {
                    std::cerr << "  - " << problem << '\n';
                }

                return kExitConfig;
            }

            std::cerr
                << "Unknown config subcommand: "
                << subcommand
                << '\n';

            return kExitUsage;
        }

        if (command == "login") {
            run_login_command(get_client_id());
            return kExitOk;
        }

        if (command.rfind("--", 0) != 0) {
            std::cerr
                << "Unknown command: "
                << command
                << "\n\n";

            print_help();

            return kExitUsage;
        }

        const LaunchOptions options =
            parse_launch_options(argc, argv);

        const std::string client_id = get_client_id();

        ensure_config_exists();

        Config config =
            apply_launch_options(
                load_config(),
                options
            );

        if (options.static_mode || options.compact_mode) {
            run_one_shot_output(
                client_id,
                config,
                options.compact_mode
            );
        } else {
            run_dashboard(client_id, config);
        }

        return kExitOk;
    } catch (const AuthExpiredError& error) {
        std::cerr << error.what() << '\n';
        return kExitAuth;
    } catch (const SpotifyAuthError& error) {
        std::cerr
            << "Error: "
            << error.what()
            << "\n\nTry signing in again:\n"
            << "  spotfetch login\n";

        return kExitAuth;
    } catch (const HttpTransportError& error) {
        std::cerr
            << "Error: "
            << error.what()
            << '\n';

        return kExitNetwork;
    } catch (const SpotifyNetworkError& error) {
        std::cerr
            << "Error: "
            << error.what()
            << '\n';

        return kExitNetwork;
    } catch (const std::exception& error) {
        std::cerr
            << "Error: "
            << error.what()
            << '\n';

        return kExitFailure;
    }
}
