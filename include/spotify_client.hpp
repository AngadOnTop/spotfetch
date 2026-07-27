#pragma once

#include "http_client.hpp"
#include "models.hpp"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

// The access token was rejected (401) or the granted scopes are
// insufficient (403). Not retryable without a new login.
class SpotifyAuthError : public std::runtime_error {
public:
    SpotifyAuthError(
        const std::string& message,
        long status_code
    );

    long status_code() const;

private:
    long status_code_;
};

// Spotify returned 429. retry_after_seconds comes from the
// Retry-After response header, defaulting to 1 when absent.
class SpotifyRateLimitError : public std::runtime_error {
public:
    SpotifyRateLimitError(
        const std::string& message,
        int retry_after_seconds
    );

    int retry_after_seconds() const;

private:
    int retry_after_seconds_;
};

// Any other non-2xx response, or a request that never completed.
class SpotifyNetworkError : public std::runtime_error {
public:
    explicit SpotifyNetworkError(
        const std::string& message
    );
};

class SpotifyClient {
public:
    explicit SpotifyClient(std::string token);

    UserProfile get_profile();

    std::vector<Track> get_top_tracks(
        std::size_t limit = 5,
        const std::string& time_range = "medium_term"
    );

    PlaybackState get_playback_state();

    std::vector<Device> get_devices();

    std::vector<Track> search_tracks(
        const std::string& query,
        std::size_t limit = 10
    );

    // Starts the given track on the active device, replacing
    // whatever is currently playing.
    void play_track(
        const std::string& track_uri
    );

    void resume();
    void pause();
    void next_track();
    void previous_track();
    void seek(int position_seconds);
    void set_volume(int volume_percent);
    void set_shuffle(bool enabled);
    void set_repeat_mode(RepeatMode mode);
    void transfer_playback(
        const std::string& device_id,
        bool start_playing = true
    );

    void set_access_token(std::string token);

private:
    std::vector<std::string> auth_headers() const;

    void require_success(
        const HttpResponse& response,
        const std::string& action
    );

    std::string access_token_;
};
