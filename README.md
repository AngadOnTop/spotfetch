# spotfetch

A live Spotify dashboard for your terminal. Fast to launch, readable at a
glance, and controllable from the keyboard — a music-focused take on
fastfetch.

```
  ✻ spotfetch                                            42 followers   @angad

  ╭ Now playing ──────────────────────────────╮ ╭ Top tracks ────────────────╮
  │                                           │ │  1  FE!N       Travis Scott│
  │ ▁▄█▂▆   ▶  FE!N                           │ │  2  SICKO MODE Travis Scott│
  │            Travis Scott  ·  UTOPIA        │ │  3  Runaway      Kanye West│
  │                                           │ │  4  Nights      Frank Ocean│
  │         ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━     │ │                            │
  │         1:12                        3:11  │ │                            │
  ╰───────────────────────────────────────────╯ ╰────────────────────────────╯
  ╭ Device ───────────────────────────────────────────────────────────────────╮
  │ MacBook Pro  ·  64%                                        ⇄ on   ↻ off   │
  ╰───────────────────────────────────────────────────────────────────────────╯

        space play   n next   ←→ seek   / search   d device   ? help   q quit
```

Press `/` to search Spotify and play a track without leaving the terminal.

## Requirements

- A C++20 compiler and CMake 3.20+
- `curl`, `nlohmann-json`, `openssl@3`
- A Spotify account (playback control needs Premium — Spotify's API
  restriction, not ours)

On macOS:

```bash
brew install cmake curl nlohmann-json openssl@3
```

## Spotify app setup

Spotfetch signs in with Authorization Code + PKCE, so there is no client
secret to manage.

1. Open the [Spotify developer dashboard](https://developer.spotify.com/dashboard)
   and create an app.
2. Add `http://127.0.0.1:8888/callback` as a redirect URI. It must match
   exactly.
3. Copy the client ID and export it:

```bash
export SPOTIFY_CLIENT_ID="your-client-id"
```

Put that line in your shell profile so it persists.

## Build

```bash
cmake -S . -B build
cmake --build build
cmake --install build     # optional: installs to <prefix>/bin/spotfetch
```

## Run

```bash
spotfetch login       # opens the browser once, saves a refresh token
spotfetch             # live dashboard
spotfetch --static    # print once and exit
spotfetch --compact   # one-line-ish summary
```

## Controls

| Key | Action |
| --- | --- |
| `space` | Play / pause |
| `n` | Next track |
| `b` | Previous track |
| `←` `→` | Seek ±10 seconds |
| `+` `-` | Volume ±5% |
| `s` | Toggle shuffle |
| `r` | Cycle repeat mode |
| `/` | Search for a track and play it |
| `d` | Select playback device |
| `?` | Toggle help |
| `q` / `esc` | Quit |

## CLI

| Command | Description |
| --- | --- |
| `spotfetch` | Launch the dashboard |
| `spotfetch login` | Sign in with Spotify |
| `spotfetch logout` | Remove the saved login |
| `spotfetch --static` | Fetch once and exit |
| `spotfetch --compact` | Compact one-shot output |
| `spotfetch --no-animation` | Disable the equalizer animation |
| `spotfetch --refresh <sec>` | Playback refresh interval (2-60) |
| `spotfetch --top <count>` | Number of top tracks (1-50) |
| `spotfetch --range <range>` | Top-track range: `short`, `medium`, `long` |
| `spotfetch --theme <name>` | Color theme |
| `spotfetch config init` | Write the default config file |
| `spotfetch config path` | Print the config file path |
| `spotfetch config validate` | Check the config file for problems |

Exit codes: `0` success, `1` general failure, `2` usage error, `3` auth
problem, `4` config problem, `5` network problem.

## Configuration

Config lives at `~/.config/spotfetch/config.json` and is written on first
run. Every value is optional; unknown keys and out-of-range numbers are
ignored rather than fatal. Run `spotfetch config validate` to see what
Spotfetch thinks of your file.

| Key | Default | Notes |
| --- | --- | --- |
| `theme` | `"spotify"` | `spotify`, `mono`, `dracula`, `nord`, `gruvbox` |
| `animation` | `true` | Equalizer animation |
| `animation_interval_ms` | `120` | 50-1000 |
| `playback_refresh_seconds` | `5` | 2-60 |
| `top_track_count` | `5` | 1-50 |
| `top_track_range` | `"medium_term"` | `short_term`, `medium_term`, `long_term` |
| `layout` | `"default"` | `default`, `compact`, `minimal` |
| `controls` | `true` | Enable keyboard control and the hint line |
| `show_account` | `true` | Follower count and account ID |
| `show_device` | `true` | Device, volume, shuffle, repeat |
| `show_top_tracks` | `true` | Top tracks section |
| `show_album_art` | `false` | Reserved; album art is not implemented yet |

The dashboard centers itself in the terminal and adapts to width on its
own: two columns at 100+ columns, stacked panels at 72-99, and a trimmed
single-panel view below that.

`NO_COLOR=1` (or `TERM=dumb`) forces the monochrome theme.

## Troubleshooting

**`SPOTIFY_CLIENT_ID is not set`** — export it, see setup above.

**`INVALID_CLIENT: Invalid redirect URI`** — the redirect URI in your
Spotify app must be exactly `http://127.0.0.1:8888/callback`.

**`No active device`** — Spotify has no device to control. Open Spotify
somewhere and start playing; the device then appears under `d`.

**Playback controls return an error** — controlling playback through the
Web API requires Spotify Premium.

**`Your Spotify login expired`** — run `spotfetch login` again.

**Nothing updates / `⚠ Unable to reach Spotify`** — Spotfetch lost its
connection and is retrying. It recovers on its own once the network is
back.

## Privacy

Spotfetch stores only your refresh token, in
`~/.config/spotfetch/auth.json`. Access tokens are kept in memory and never
written to disk. There is no client secret, no telemetry, and no server
other than the one-shot localhost listener used during login.

## Notes

The equalizer is decorative. It is not an audio-frequency visualizer —
Spotify's API does not expose the audio stream. Top tracks come from
Spotify's affinity ranking, which is not a play count, so Spotfetch does
not display one.
