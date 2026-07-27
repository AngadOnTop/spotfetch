#include "spotify_client.hpp"
#include "http_client.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

RepeatMode parse_repeat_mode(
    const std::string& value
) {
    if (value == "context") {
        return RepeatMode::Context;
    }

    if (value == "track") {
        return RepeatMode::Track;
    }

    return RepeatMode::Off;
}

std::string repeat_mode_to_api(RepeatMode mode) {
    switch (mode) {
    case RepeatMode::Context:
        return "context";
    case RepeatMode::Track:
        return "track";
    case RepeatMode::Off:
    default:
        return "off";
    }
}

Track parse_track(const nlohmann::json& item) {
    Track track{};

    if (item.contains("id") && item["id"].is_string()) {
        track.id = item["id"].get<std::string>();
    }

    if (item.contains("uri") && item["uri"].is_string()) {
        track.uri = item["uri"].get<std::string>();
    }

    if (item.contains("name") && item["name"].is_string()) {
        track.name = item["name"].get<std::string>();
    }

    if (
        item.contains("album") &&
        item["album"].is_object() &&
        item["album"].contains("name")
    ) {
        track.album =
            item["album"]["name"].get<std::string>();
    }

    if (
        item.contains("album") &&
        item["album"].is_object() &&
        item["album"].contains("images") &&
        item["album"]["images"].is_array() &&
        !item["album"]["images"].empty()
    ) {
        track.album_art_url =
            item["album"]["images"]
                .at(0)
                .value("url", std::string{});
    }

    if (
        item.contains("artists") &&
        item["artists"].is_array() &&
        !item["artists"].empty()
    ) {
        track.artist =
            item["artists"]
                .at(0)
                .at("name")
                .get<std::string>();
    } else if (
        item.contains("show") &&
        item["show"].is_object() &&
        item["show"].contains("name")
    ) {
        track.artist =
            item["show"]["name"].get<std::string>();
    } else {
        track.artist = "Unknown artist";
    }

    if (
        item.contains("duration_ms") &&
        item["duration_ms"].is_number_integer()
    ) {
        track.duration_seconds =
            item["duration_ms"].get<int>() / 1000;
    }

    return track;
}

Device parse_device(const nlohmann::json& data) {
    Device device{};

    device.id = data.value("id", std::string{});
    device.name = data.value("name", std::string{});
    device.type = data.value("type", std::string{});
    device.volume_percent =
        data.value("volume_percent", 0);
    device.is_active =
        data.value("is_active", false);
    device.is_private_session =
        data.value("is_private_session", false);
    device.is_restricted =
        data.value("is_restricted", false);

    return device;
}

// Left deliberately blank: the renderer owns the user-facing
// "nothing playing" copy, not the API layer.
PlaybackState empty_playback_state() {
    PlaybackState state{};
    state.has_active_playback = false;
    return state;
}

// Spotify error bodies are JSON like {"error":{"message":"..."}}.
// Fall back to the raw body when it is not.
std::string extract_error_message(
    const std::string& body
) {
    try {
        const nlohmann::json data =
            nlohmann::json::parse(body);

        if (
            data.contains("error") &&
            data["error"].is_object() &&
            data["error"].contains("message")
        ) {
            return data["error"]["message"]
                .get<std::string>();
        }
    } catch (const std::exception&) {
        // Fall through to the raw body.
    }

    return body;
}

int parse_retry_after(
    const HttpResponse& response
) {
    const std::optional<std::string> value =
        find_header(response, "Retry-After");

    if (!value.has_value()) {
        return 1;
    }

    try {
        return std::max(1, std::stoi(*value));
    } catch (const std::exception&) {
        return 1;
    }
}

} // namespace

SpotifyAuthError::SpotifyAuthError(
    const std::string& message,
    long status_code
)
    : std::runtime_error(message),
      status_code_(status_code) {
}

long SpotifyAuthError::status_code() const {
    return status_code_;
}

SpotifyRateLimitError::SpotifyRateLimitError(
    const std::string& message,
    int retry_after_seconds
)
    : std::runtime_error(message),
      retry_after_seconds_(retry_after_seconds) {
}

int SpotifyRateLimitError::retry_after_seconds() const {
    return retry_after_seconds_;
}

SpotifyNetworkError::SpotifyNetworkError(
    const std::string& message
)
    : std::runtime_error(message) {
}

SpotifyClient::SpotifyClient(std::string token)
    : access_token_(std::move(token)) {
}

std::vector<std::string> SpotifyClient::auth_headers() const {
    return {
        "Authorization: Bearer " + access_token_
    };
}

void SpotifyClient::require_success(
    const HttpResponse& response,
    const std::string& action
) {
    if (
        response.status_code >= 200 &&
        response.status_code < 300
    ) {
        return;
    }

    const std::string detail =
        extract_error_message(response.body);

    if (
        response.status_code == 401 ||
        response.status_code == 403
    ) {
        throw SpotifyAuthError(
            action + " was rejected: " + detail,
            response.status_code
        );
    }

    if (response.status_code == 429) {
        throw SpotifyRateLimitError(
            action + " was rate limited",
            parse_retry_after(response)
        );
    }

    throw SpotifyNetworkError(
        action +
        " failed with status " +
        std::to_string(response.status_code) +
        ": " +
        detail
    );
}

UserProfile SpotifyClient::get_profile() {
    const HttpResponse response = http_get_response(
        "https://api.spotify.com/v1/me",
        auth_headers()
    );

    require_success(response, "Profile request");

    try {
        const nlohmann::json data =
            nlohmann::json::parse(response.body);

        UserProfile profile{};

        profile.id =
            data.at("id").get<std::string>();

        if (
            data.contains("display_name") &&
            data["display_name"].is_string() &&
            !data["display_name"].get<std::string>().empty()
        ) {
            profile.display_name =
                data["display_name"].get<std::string>();
        } else {
            profile.display_name = profile.id;
        }

        if (
            data.contains("followers") &&
            data["followers"].is_object() &&
            data["followers"].contains("total") &&
            data["followers"]["total"].is_number_integer()
        ) {
            profile.followers =
                data["followers"]["total"].get<int>();
        }

        return profile;
    } catch (const nlohmann::json::exception& error) {
        throw std::runtime_error(
            std::string(
                "Invalid Spotify profile response: "
            ) +
            error.what()
        );
    }
}

std::vector<Track> SpotifyClient::get_top_tracks(
    std::size_t limit,
    const std::string& time_range
) {
    if (limit < 1 || limit > 50) {
        throw std::invalid_argument(
            "Top-tracks limit must be between 1 and 50"
        );
    }

    const std::string url =
        "https://api.spotify.com/v1/me/top/tracks"
        "?time_range=" +
        time_range +
        "&limit=" +
        std::to_string(limit);

    const HttpResponse response =
        http_get_response(url, auth_headers());

    require_success(response, "Top tracks request");

    try {
        const nlohmann::json data =
            nlohmann::json::parse(response.body);

        std::vector<Track> tracks;
        tracks.reserve(limit);

        for (const auto& item : data.at("items")) {
            tracks.push_back(parse_track(item));
        }

        return tracks;
    } catch (const nlohmann::json::exception& error) {
        throw std::runtime_error(
            std::string(
                "Invalid Spotify top-tracks response: "
            ) +
            error.what()
        );
    }
}

PlaybackState SpotifyClient::get_playback_state() {
    const HttpResponse response = http_get_response(
        "https://api.spotify.com/v1/me/player",
        auth_headers()
    );

    if (response.status_code == 204) {
        return empty_playback_state();
    }

    require_success(response, "Playback state request");

    try {
        const nlohmann::json data =
            nlohmann::json::parse(response.body);

        PlaybackState state{};

        if (
            data.contains("item") &&
            !data["item"].is_null()
        ) {
            state.track = parse_track(data.at("item"));
            state.has_active_playback = true;
        } else {
            state.has_active_playback = false;
        }

        if (
            data.contains("device") &&
            data["device"].is_object()
        ) {
            state.device =
                parse_device(data.at("device"));
        }

        if (
            data.contains("progress_ms") &&
            data["progress_ms"].is_number_integer()
        ) {
            state.progress_seconds =
                data["progress_ms"].get<int>() / 1000;
        }

        state.is_playing =
            data.value("is_playing", false);

        state.shuffle_enabled =
            data.value("shuffle_state", false);

        state.repeat_mode = parse_repeat_mode(
            data.value("repeat_state", "off")
        );

        return state;
    } catch (const nlohmann::json::exception& error) {
        throw std::runtime_error(
            std::string(
                "Invalid playback state response: "
            ) +
            error.what()
        );
    }
}

std::vector<Device> SpotifyClient::get_devices() {
    const HttpResponse response = http_get_response(
        "https://api.spotify.com/v1/me/player/devices",
        auth_headers()
    );

    require_success(response, "Device list request");

    try {
        const nlohmann::json data =
            nlohmann::json::parse(response.body);

        std::vector<Device> devices;

        for (const auto& item : data.at("devices")) {
            devices.push_back(parse_device(item));
        }

        return devices;
    } catch (const nlohmann::json::exception& error) {
        throw std::runtime_error(
            std::string(
                "Invalid device list response: "
            ) +
            error.what()
        );
    }
}

void SpotifyClient::resume() {
    require_success(
        http_put_response(
            "https://api.spotify.com/v1/me/player/play",
            auth_headers()
        ),
        "Resume playback"
    );
}

void SpotifyClient::pause() {
    require_success(
        http_put_response(
            "https://api.spotify.com/v1/me/player/pause",
            auth_headers()
        ),
        "Pause playback"
    );
}

void SpotifyClient::next_track() {
    require_success(
        http_post_response(
            "https://api.spotify.com/v1/me/player/next",
            auth_headers()
        ),
        "Skip to next track"
    );
}

void SpotifyClient::previous_track() {
    require_success(
        http_post_response(
            "https://api.spotify.com/v1/me/player/previous",
            auth_headers()
        ),
        "Skip to previous track"
    );
}

void SpotifyClient::seek(int position_seconds) {
    const int position_ms =
        std::max(0, position_seconds) * 1000;

    require_success(
        http_put_response(
            "https://api.spotify.com/v1/me/player/seek"
            "?position_ms=" +
            std::to_string(position_ms),
            auth_headers()
        ),
        "Seek playback"
    );
}

void SpotifyClient::set_volume(int volume_percent) {
    const int clamped =
        std::max(0, std::min(100, volume_percent));

    require_success(
        http_put_response(
            "https://api.spotify.com/v1/me/player/volume"
            "?volume_percent=" +
            std::to_string(clamped),
            auth_headers()
        ),
        "Set volume"
    );
}

void SpotifyClient::set_shuffle(bool enabled) {
    require_success(
        http_put_response(
            "https://api.spotify.com/v1/me/player/shuffle"
            "?state=" +
            std::string(enabled ? "true" : "false"),
            auth_headers()
        ),
        "Set shuffle"
    );
}

void SpotifyClient::set_repeat_mode(RepeatMode mode) {
    require_success(
        http_put_response(
            "https://api.spotify.com/v1/me/player/repeat"
            "?state=" +
            repeat_mode_to_api(mode),
            auth_headers()
        ),
        "Set repeat mode"
    );
}

void SpotifyClient::transfer_playback(
    const std::string& device_id,
    bool start_playing
) {
    const nlohmann::json body{
        {"device_ids", nlohmann::json::array({device_id})},
        {"play", start_playing}
    };

    auto headers = auth_headers();
    headers.push_back("Content-Type: application/json");

    require_success(
        http_put_response(
            "https://api.spotify.com/v1/me/player",
            headers,
            body.dump()
        ),
        "Transfer playback"
    );
}

std::vector<Track> SpotifyClient::search_tracks(
    const std::string& query,
    std::size_t limit
) {
    if (query.empty()) {
        return {};
    }

    const HttpResponse response = http_get_response(
        "https://api.spotify.com/v1/search"
        "?type=track&limit=" +
        std::to_string(limit) +
        "&q=" +
        url_encode_component(query),
        auth_headers()
    );

    require_success(response, "Track search");

    try {
        const nlohmann::json data =
            nlohmann::json::parse(response.body);

        std::vector<Track> tracks;

        if (
            !data.contains("tracks") ||
            !data["tracks"].contains("items")
        ) {
            return tracks;
        }

        for (const auto& item : data["tracks"]["items"]) {
            if (item.is_object()) {
                tracks.push_back(parse_track(item));
            }
        }

        return tracks;
    } catch (const nlohmann::json::exception& error) {
        throw std::runtime_error(
            std::string("Invalid search response: ") +
            error.what()
        );
    }
}

void SpotifyClient::play_track(
    const std::string& track_uri
) {
    const nlohmann::json body{
        {"uris", nlohmann::json::array({track_uri})}
    };

    auto headers = auth_headers();
    headers.push_back("Content-Type: application/json");

    require_success(
        http_put_response(
            "https://api.spotify.com/v1/me/player/play",
            headers,
            body.dump()
        ),
        "Start playback"
    );
}

void SpotifyClient::set_access_token(std::string token) {
    access_token_ = std::move(token);
}
