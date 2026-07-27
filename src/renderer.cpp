#include "renderer.hpp"

#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/color.hpp>
#include <ftxui/screen/string.hpp>

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

// The dashboard is centered inside the terminal rather than
// stretched across it, so wide windows gain margin instead of
// unreadably long lines.
constexpr int kMaxContentWidth = 108;
constexpr int kTopTracksColumnWidth = 46;

// Vertical bar heights per animation frame, 1-5.
const std::vector<std::vector<int>> kEqualizerFrames{
    {1, 3, 5, 2, 4},
    {2, 5, 3, 4, 1},
    {4, 2, 5, 1, 3},
    {3, 4, 1, 5, 2},
    {5, 1, 4, 3, 2}
};

// Index 0 is unused; heights are 1-based and span the full glyph
// ladder so a peak actually reaches a solid block.
const char* kBarChars[] = {
    " ", "▁", "▂", "▄", "▆", "█"
};

const char* kSpinnerFrames[] = {
    "⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏"
};

enum class Layout {
    Narrow,
    Medium,
    Wide
};

Layout layout_for(
    int terminal_width,
    const Config& config
) {
    if (config.layout == "minimal") {
        return Layout::Narrow;
    }

    if (config.layout == "compact") {
        return
            terminal_width < 72
                ? Layout::Narrow
                : Layout::Medium;
    }

    if (terminal_width < 72) {
        return Layout::Narrow;
    }

    if (terminal_width < 100) {
        return Layout::Medium;
    }

    return Layout::Wide;
}

int content_width_for(int terminal_width) {
    return std::clamp(
        terminal_width - 4,
        24,
        kMaxContentWidth
    );
}

std::string truncate(
    const std::string& value,
    int max_width
) {
    if (max_width <= 0) {
        return "";
    }

    if (
        static_cast<int>(ftxui::string_width(value)) <=
        max_width
    ) {
        return value;
    }

    const std::vector<std::string> glyphs =
        ftxui::Utf8ToGlyphs(value);

    std::string result;
    int width = 0;

    for (const std::string& glyph : glyphs) {
        const int glyph_width =
            static_cast<int>(
                ftxui::string_width(glyph)
            );

        if (width + glyph_width > max_width - 1) {
            break;
        }

        result += glyph;
        width += glyph_width;
    }

    return result + "…";
}

std::string format_time(int total_seconds) {
    const int minutes = total_seconds / 60;
    const int seconds = total_seconds % 60;

    std::ostringstream stream;
    stream << minutes << ':'
           << std::setfill('0') << std::setw(2)
           << seconds;

    return stream.str();
}

std::string repeat_glyph(
    const std::string& glyph,
    int count
) {
    std::string result;

    for (int i = 0; i < count; ++i) {
        result += glyph;
    }

    return result;
}

std::string repeat_mode_label(RepeatMode mode) {
    switch (mode) {
    case RepeatMode::Context:
        return "all";
    case RepeatMode::Track:
        return "track";
    case RepeatMode::Off:
    default:
        return "off";
    }
}

ftxui::Color notification_color(
    NotificationType type,
    const Theme& theme
) {
    switch (type) {
    case NotificationType::Success:
        return theme.success;
    case NotificationType::Warning:
        return theme.warning;
    case NotificationType::Error:
        return theme.error;
    case NotificationType::Info:
    default:
        return theme.accent;
    }
}

ftxui::Element gap() {
    return ftxui::text("");
}

// A titled rounded box. Every child sets its own color, because
// the border color would otherwise be inherited by the contents.
ftxui::Element panel(
    const std::string& title,
    ftxui::Element content,
    const Theme& theme
) {
    using namespace ftxui;

    return window(
        hbox({
            text(" ") | color(theme.rule),
            text(title) | color(theme.muted),
            text(" ") | color(theme.rule)
        }),
        hbox({
            text(" "),
            std::move(content) | flex,
            text(" ")
        }),
        ROUNDED
    ) | color(theme.rule);
}

ftxui::Element build_equalizer(
    const AppState& state,
    const Theme& theme
) {
    using namespace ftxui;

    const PlaybackState& playback = state.playback;

    if (!playback.has_active_playback) {
        return text("♫") | color(theme.muted);
    }

    const std::vector<int>& frame =
        kEqualizerFrames[
            static_cast<std::size_t>(
                state.animation_frame
            ) % kEqualizerFrames.size()
        ];

    Elements bars;

    for (int height : frame) {
        const int clamped =
            std::clamp(height, 0, 5);

        bars.push_back(
            text(kBarChars[clamped]) |
                color(
                    playback.is_playing
                        ? theme.accent
                        : theme.muted
                )
        );
    }

    return hbox(std::move(bars));
}

ftxui::Element build_status_glyph(
    const AppState& state,
    const Theme& theme
) {
    using namespace ftxui;

    if (state.loading) {
        const std::size_t index =
            static_cast<std::size_t>(
                state.animation_frame
            ) % (sizeof(kSpinnerFrames) /
                 sizeof(kSpinnerFrames[0]));

        return text(kSpinnerFrames[index]) |
            color(theme.accent);
    }

    if (!state.playback.has_active_playback) {
        return text("·") | color(theme.muted);
    }

    if (state.playback.is_playing) {
        return text("▶") | color(theme.accent);
    }

    return text("⏸") | color(theme.muted);
}

ftxui::Element build_progress_bar(
    const AppState& state,
    const Theme& theme,
    int width
) {
    using namespace ftxui;

    const PlaybackState& playback = state.playback;

    float progress = 0.0F;

    if (playback.track.duration_seconds > 0) {
        progress =
            static_cast<float>(playback.progress_seconds) /
            static_cast<float>(
                playback.track.duration_seconds
            );

        progress = std::clamp(progress, 0.0F, 1.0F);
    }

    const int bar_width = std::max(8, width);

    const int filled =
        std::clamp(
            static_cast<int>(
                progress * static_cast<float>(bar_width)
            ),
            0,
            bar_width
        );

    // While offline the local tick is a guess, so the bar is
    // drawn muted rather than in the accent color.
    const ftxui::Color filled_color =
        state.offline
            ? theme.muted
            : theme.accent;

    return vbox({
        hbox({
            text(repeat_glyph("━", filled)) |
                color(filled_color),
            text(repeat_glyph("━", bar_width - filled)) |
                color(theme.rule)
        }),
        hbox({
            text(format_time(playback.progress_seconds)) |
                color(theme.muted),
            filler(),
            text(
                format_time(
                    playback.track.duration_seconds
                )
            ) | color(theme.muted)
        }) | size(WIDTH, EQUAL, bar_width)
    });
}

ftxui::Element build_now_playing(
    const AppState& state,
    const Theme& theme,
    Layout layout,
    int width
) {
    using namespace ftxui;

    const PlaybackState& playback = state.playback;

    // Interior width, minus the panel border and padding.
    const int inner = std::max(12, width - 6);

    if (!playback.has_active_playback) {
        return panel(
            "Now playing",
            vbox({
                gap(),
                hbox({
                    build_status_glyph(state, theme),
                    text("  "),
                    text("Nothing playing") |
                        color(theme.foreground)
                }),
                gap(),
                text(
                    truncate(
                        "Start playback in Spotify, or press / "
                        "to search for a track.",
                        inner
                    )
                ) | color(theme.muted),
                gap()
            }),
            theme
        );
    }

    const int eq_width = layout == Layout::Wide ? 8 : 0;
    const int text_width = inner - eq_width;

    std::string subtitle = playback.track.artist;

    if (
        layout != Layout::Narrow &&
        !playback.track.album.empty()
    ) {
        subtitle += "  ·  " + playback.track.album;
    }

    Element details = vbox({
        hbox({
            build_status_glyph(state, theme),
            text("  "),
            text(
                truncate(playback.track.name, text_width - 3)
            ) | bold | color(theme.foreground)
        }),
        hbox({
            text("   "),
            text(truncate(subtitle, text_width - 3)) |
                color(theme.muted)
        }),
        gap(),
        build_progress_bar(state, theme, text_width)
    });

    if (layout != Layout::Wide) {
        return panel(
            "Now playing",
            vbox({gap(), std::move(details), gap()}),
            theme
        );
    }

    return panel(
        "Now playing",
        hbox({
            // Sits on the title row, not floating mid-panel.
            vbox({
                gap(),
                build_equalizer(state, theme),
                filler()
            }) | size(WIDTH, EQUAL, eq_width),
            vbox({
                gap(),
                std::move(details),
                gap()
            }) | flex
        }),
        theme
    );
}

ftxui::Element build_device_panel(
    const AppState& state,
    const Theme& theme,
    int width
) {
    using namespace ftxui;

    const PlaybackState& playback = state.playback;
    const int inner = std::max(12, width - 6);

    Elements cells;

    if (playback.device.name.empty()) {
        cells.push_back(
            text("No active device") | color(theme.error)
        );
    } else {
        cells.push_back(
            text(
                truncate(playback.device.name, inner / 3)
            ) | color(theme.foreground)
        );

        cells.push_back(
            text(
                "  ·  " +
                std::to_string(
                    playback.device.volume_percent
                ) +
                "%"
            ) | color(theme.muted)
        );
    }

    cells.push_back(filler());

    const bool shuffling = playback.shuffle_enabled;

    cells.push_back(
        text(
            std::string("⇄ ") +
            (shuffling ? "on" : "off")
        ) | color(shuffling ? theme.accent : theme.muted)
    );

    cells.push_back(text("   "));

    const bool repeating =
        playback.repeat_mode != RepeatMode::Off;

    cells.push_back(
        text(
            "↻ " + repeat_mode_label(playback.repeat_mode)
        ) | color(repeating ? theme.accent : theme.muted)
    );

    return panel("Device", hbox(std::move(cells)), theme);
}

ftxui::Element build_top_tracks(
    const std::vector<Track>& tracks,
    const Theme& theme,
    int width
) {
    using namespace ftxui;

    const int inner = std::max(12, width - 6);

    if (tracks.empty()) {
        return panel(
            "Top tracks",
            vbox({
                gap(),
                text(
                    truncate(
                        "No top-track history yet. "
                        "Listen for a while and check back.",
                        inner
                    )
                ) | color(theme.warning),
                gap()
            }),
            theme
        );
    }

    // Artists get a fixed-ish share so they are not shaved down
    // to a couple of letters in the narrow side column.
    const int artist_width =
        std::clamp(inner * 2 / 5, 10, 22);

    const int name_width =
        std::max(8, inner - artist_width - 6);

    Elements rows;

    for (std::size_t i = 0; i < tracks.size(); ++i) {
        const Track& track = tracks[i];

        const std::string index =
            (i < 9 ? " " : "") +
            std::to_string(i + 1);

        rows.push_back(
            hbox({
                text(index + "  ") | color(theme.muted),
                text(
                    truncate(track.name, name_width)
                ) | color(theme.foreground),
                filler(),
                text(
                    truncate(track.artist, artist_width)
                ) | color(theme.muted)
            })
        );
    }

    return panel(
        "Top tracks",
        vbox(std::move(rows)),
        theme
    );
}

ftxui::Element build_hints(
    const Theme& theme,
    Layout layout
) {
    using namespace ftxui;

    std::string hints;

    switch (layout) {
    case Layout::Wide:
        hints =
            "space play   n next   b prev   ←→ seek   "
            "+- vol   / search   d device   ? help   q quit";
        break;

    case Layout::Medium:
        hints =
            "space play   n next   / search   "
            "d device   ? help   q quit";
        break;

    case Layout::Narrow:
    default:
        hints = "/ search   ? help   q quit";
        break;
    }

    return text(hints) | color(theme.muted) | center;
}

ftxui::Element build_overlay(
    ftxui::Elements rows,
    const Theme& theme,
    int width
) {
    using namespace ftxui;

    Elements padded{gap()};

    for (ftxui::Element& row : rows) {
        padded.push_back(
            hbox({
                text("  "),
                std::move(row) | flex,
                text("  ")
            })
        );
    }

    padded.push_back(gap());

    // clear_under stops the dimmed dashboard bleeding through,
    // and the surface fill makes the overlay read as a card
    // floating above the panels rather than cut into them.
    return vbox(std::move(padded)) |
        size(WIDTH, EQUAL, width) |
        bgcolor(theme.surface) |
        borderRounded |
        color(theme.rule) |
        bgcolor(theme.surface) |
        clear_under |
        center;
}

ftxui::Element build_help_overlay(
    const Theme& theme,
    int width
) {
    using namespace ftxui;

    auto row = [&](
        const std::string& key,
        const std::string& description
    ) {
        return hbox({
            text(key) |
                color(theme.accent) |
                size(WIDTH, EQUAL, 12),
            text(description) | color(theme.foreground)
        });
    };

    return build_overlay(
        Elements{
            text("Keyboard controls") |
                color(theme.foreground) |
                bold,
            gap(),
            row("space", "Play / pause"),
            row("n", "Next track"),
            row("b", "Previous track"),
            row("← →", "Seek ±10 seconds"),
            row("+ -", "Volume ±5%"),
            row("s", "Toggle shuffle"),
            row("r", "Cycle repeat mode"),
            row("/", "Search for a track"),
            row("d", "Select playback device"),
            row("?", "Toggle this help"),
            row("q", "Quit"),
            gap(),
            text("Press ? or esc to close") |
                color(theme.muted)
        },
        theme,
        std::min(52, width)
    );
}

ftxui::Element build_device_picker(
    const std::vector<Device>& devices,
    int selection,
    const Theme& theme,
    int width
) {
    using namespace ftxui;

    Elements rows{
        text("Select device") |
            color(theme.foreground) |
            bold,
        gap()
    };

    if (devices.empty()) {
        rows.push_back(
            text("No devices available") |
                color(theme.warning)
        );
    }

    for (std::size_t i = 0; i < devices.size(); ++i) {
        const Device& device = devices[i];

        const bool selected =
            static_cast<int>(i) == selection;

        std::string label = device.name;

        if (!device.type.empty()) {
            label += " (" + device.type + ")";
        }

        if (device.is_active) {
            label += " · active";
        }

        rows.push_back(
            hbox({
                text(selected ? "› " : "  ") |
                    color(theme.accent),
                text(label) |
                    color(
                        selected
                            ? theme.accent
                            : theme.foreground
                    )
            })
        );
    }

    rows.push_back(gap());

    rows.push_back(
        text("↑↓ navigate   enter select   esc close") |
            color(theme.muted)
    );

    return build_overlay(
        std::move(rows),
        theme,
        std::min(56, width)
    );
}

ftxui::Element build_search_overlay(
    const AppState& state,
    const Theme& theme,
    int width
) {
    using namespace ftxui;

    const int overlay_width = std::min(72, width);
    const int inner = overlay_width - 6;

    // A block cursor makes it obvious the field has focus, which
    // matters because this is not a real focused input widget.
    Elements input_cells{
        text("  ") | color(theme.accent),
        text(truncate(state.search_query, inner - 4)) |
            color(theme.foreground)
    };

    input_cells.push_back(
        text("▌") | color(theme.accent)
    );

    input_cells.push_back(filler());

    Elements rows{
        hbox({
            text("Search") |
                color(theme.foreground) |
                bold,
            filler(),
            text(
                state.searching
                    ? "searching…"
                    : (state.search_results.empty()
                           ? ""
                           : std::to_string(
                                 state.search_results.size()
                             ) + " results")
            ) | color(theme.muted)
        }),
        gap(),
        hbox(std::move(input_cells)) |
            borderRounded |
            color(
                state.searching
                    ? theme.muted
                    : theme.accent
            )
    };

    if (state.search_results.empty()) {
        rows.push_back(gap());

        rows.push_back(
            text(
                state.search_query.empty()
                    ? "Type a track name, then press enter."
                    : (state.searching
                           ? "Searching Spotify…"
                           : "Press enter to search.")
            ) | color(theme.muted)
        );
    }

    const int artist_width = std::max(8, inner / 3);
    const int name_width =
        std::max(8, inner - artist_width - 4);

    for (
        std::size_t i = 0;
        i < state.search_results.size();
        ++i
    ) {
        const Track& track = state.search_results[i];

        const bool selected =
            static_cast<int>(i) == state.search_selection;

        rows.push_back(
            hbox({
                text(selected ? "› " : "  ") |
                    color(theme.accent),
                text(
                    truncate(track.name, name_width)
                ) | color(
                        selected
                            ? theme.accent
                            : theme.foreground
                    ),
                filler(),
                text(
                    truncate(track.artist, artist_width)
                ) | color(theme.muted)
            })
        );
    }

    rows.push_back(gap());

    rows.push_back(
        text("enter play   ↑↓ select   esc close") |
            color(theme.muted)
    );

    return build_overlay(
        std::move(rows),
        theme,
        overlay_width
    );
}

ftxui::Element build_header(
    const AppState& state,
    const Theme& theme,
    Layout layout
) {
    using namespace ftxui;

    Elements cells{
        text("✻ ") | color(theme.accent),
        text("spotfetch") | bold | color(theme.foreground)
    };

    if (state.offline) {
        cells.push_back(
            text("   ⚠ offline, retrying…") |
                color(theme.warning)
        );
    }

    cells.push_back(filler());

    if (
        layout != Layout::Narrow &&
        state.profile.followers > 0
    ) {
        cells.push_back(
            text(
                std::to_string(state.profile.followers) +
                " followers   "
            ) | color(theme.muted)
        );
    }

    if (!state.profile.display_name.empty()) {
        cells.push_back(
            text("@" + state.profile.display_name) |
                color(theme.muted)
        );
    }

    return hbox(std::move(cells));
}

} // namespace

ftxui::Element build_dashboard(
    const AppState& state,
    const Config& config,
    const Theme& theme,
    int terminal_width
) {
    using namespace ftxui;

    const Layout layout =
        layout_for(terminal_width, config);

    const int width = content_width_for(terminal_width);

    Elements sections{
        build_header(state, theme, layout),
        gap()
    };

    const bool wants_top_tracks =
        config.show_top_tracks &&
        layout != Layout::Narrow;

    if (layout == Layout::Wide && wants_top_tracks) {
        // Side by side: playback on the left, history on the
        // right, so neither column runs unreadably wide.
        const int right = kTopTracksColumnWidth;
        const int left = width - right - 1;

        sections.push_back(
            hbox({
                build_now_playing(
                    state,
                    theme,
                    layout,
                    left
                ) | size(WIDTH, EQUAL, left),
                text(" "),
                build_top_tracks(
                    state.top_tracks,
                    theme,
                    right
                ) | size(WIDTH, EQUAL, right)
            })
        );
    } else {
        sections.push_back(
            build_now_playing(state, theme, layout, width)
        );

        if (wants_top_tracks) {
            sections.push_back(
                build_top_tracks(
                    state.top_tracks,
                    theme,
                    width
                )
            );
        }
    }

    if (config.show_device) {
        sections.push_back(
            build_device_panel(state, theme, width)
        );
    }

    if (config.controls) {
        sections.push_back(gap());
        sections.push_back(build_hints(theme, layout));
    }

    if (!state.notification.empty()) {
        sections.push_back(
            text(state.notification) |
                color(
                    notification_color(
                        state.notification_type,
                        theme
                    )
                ) |
                center
        );
    }

    Element dashboard =
        vbox(std::move(sections)) |
        size(WIDTH, EQUAL, width);

    // Center the whole block in the terminal, both axes.
    dashboard = vbox({
        filler(),
        hbox({
            filler(),
            std::move(dashboard),
            filler()
        }),
        filler()
    });

    if (state.search_visible) {
        return dbox({
            std::move(dashboard) | dim,
            build_search_overlay(state, theme, width)
        });
    }

    if (state.help_visible) {
        return dbox({
            std::move(dashboard) | dim,
            build_help_overlay(theme, width)
        });
    }

    if (state.device_picker_visible) {
        return dbox({
            std::move(dashboard) | dim,
            build_device_picker(
                state.devices,
                state.device_picker_selection,
                theme,
                width
            )
        });
    }

    return dashboard;
}

void print_static_output(
    const AppState& state,
    const Config& config,
    const Theme& theme
) {
    const AnsiTheme ansi = resolve_ansi_theme(theme);
    const PlaybackState& playback = state.playback;

    std::cout
        << ansi.accent << "✻ " << ansi.reset
        << ansi.bold << "spotfetch" << ansi.reset;

    if (!state.profile.display_name.empty()) {
        std::cout
            << ansi.muted
            << "  @"
            << state.profile.display_name
            << ansi.reset;
    }

    std::cout << "\n\n";

    if (playback.has_active_playback) {
        std::cout
            << (playback.is_playing ? "▶  " : "⏸  ")
            << ansi.bold
            << playback.track.name
            << ansi.reset
            << '\n';

        std::cout
            << "   "
            << ansi.muted
            << playback.track.artist;

        if (!playback.track.album.empty()) {
            std::cout << " · " << playback.track.album;
        }

        std::cout << ansi.reset << '\n';

        std::cout
            << "   "
            << ansi.muted
            << format_time(playback.progress_seconds)
            << " / "
            << format_time(
                   playback.track.duration_seconds
               )
            << ansi.reset
            << '\n';
    } else {
        std::cout
            << "·  "
            << ansi.muted
            << "Nothing playing"
            << ansi.reset
            << '\n';
    }

    if (config.show_device && !playback.device.name.empty()) {
        std::cout
            << '\n'
            << playback.device.name
            << ansi.muted
            << " · "
            << playback.device.volume_percent
            << "%"
            << ansi.reset
            << '\n';
    }

    if (config.show_top_tracks && !state.top_tracks.empty()) {
        std::cout
            << '\n'
            << ansi.muted
            << "Top tracks"
            << ansi.reset
            << '\n';

        for (std::size_t i = 0; i < state.top_tracks.size(); ++i) {
            const Track& track = state.top_tracks[i];

            std::cout
                << ansi.muted
                << (i < 9 ? "  " : " ")
                << (i + 1)
                << "  "
                << ansi.reset
                << track.name
                << ansi.muted
                << "  ·  "
                << track.artist
                << ansi.reset
                << '\n';
        }
    }
}

void print_compact_output(
    const AppState& state,
    const Config& config,
    const Theme& theme
) {
    const AnsiTheme ansi = resolve_ansi_theme(theme);
    const PlaybackState& playback = state.playback;

    if (!playback.has_active_playback) {
        std::cout
            << ansi.muted
            << "Nothing playing"
            << ansi.reset
            << '\n';

        return;
    }

    std::cout
        << (playback.is_playing ? "▶ " : "⏸ ")
        << ansi.bold
        << playback.track.name
        << ansi.reset
        << ansi.muted
        << " — "
        << playback.track.artist
        << ansi.reset
        << '\n';

    float progress = 0.0F;

    if (playback.track.duration_seconds > 0) {
        progress =
            static_cast<float>(playback.progress_seconds) /
            static_cast<float>(
                playback.track.duration_seconds
            );

        progress = std::clamp(progress, 0.0F, 1.0F);
    }

    const int bar_width = 24;

    const int filled =
        std::clamp(
            static_cast<int>(
                progress * static_cast<float>(bar_width)
            ),
            0,
            bar_width
        );

    std::cout << ansi.accent;

    for (int i = 0; i < filled; ++i) {
        std::cout << "█";
    }

    std::cout << ansi.reset << ansi.muted;

    for (int i = filled; i < bar_width; ++i) {
        std::cout << "░";
    }

    std::cout
        << "  "
        << format_time(playback.progress_seconds)
        << " / "
        << format_time(playback.track.duration_seconds)
        << ansi.reset
        << '\n';

    if (config.show_device && !playback.device.name.empty()) {
        std::cout
            << ansi.muted
            << playback.device.name
            << " · "
            << playback.device.volume_percent
            << "%"
            << ansi.reset
            << '\n';
    }
}
