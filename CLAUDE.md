# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Spotfetch — C++20 terminal Spotify dashboard (fastfetch-style), FTXUI UI, Spotify Web API. `PRODUCT.md` holds the product/UX/engineering plan toward v1.0 and is the source of truth for intended features; read it before adding user-facing behavior.

## Build & run

```bash
cmake -S . -B build          # first configure; FetchContent pulls FTXUI v7.0.1
cmake --build build          # binary at build/spotfetch
cmake --install build        # installs to <prefix>/bin/spotfetch
```

System deps (Homebrew on macOS): `curl`, `nlohmann-json`, `openssl@3`. There is no test suite and no linter configured.

Running requires `SPOTIFY_CLIENT_ID` in the environment (PKCE flow, no client secret). Redirect URI is hardcoded `http://127.0.0.1:8888/callback` — must match the Spotify app settings.

```bash
export SPOTIFY_CLIENT_ID=...
./build/spotfetch login      # browser OAuth, stores refresh token
./build/spotfetch            # live TUI
./build/spotfetch --static   # one-shot, fastfetch-style
```

CLI surface (parsed in `src/app.cpp`): `login`, `logout`, `config init|path|validate`, `--static`, `--compact`, `--no-animation`, `--refresh <sec>`, `--top <n>`, `--range short|medium|long`, `--theme <name>`, `--version`, `--help`. Exit codes are meaningful: 0 ok, 1 failure, 2 usage, 3 auth, 4 config, 5 network.

Note: `build/` is committed to the repo, so builds produce noisy git diffs.

## Architecture

Layers, bottom-up — each file depends only on the ones below it:

- `http_client.cpp` — libcurl wrapper. `http_*_response` variants return `HttpResponse{status_code, body, headers}`; the plain `http_get`/`http_post_form` throw on failure. Use the `_response` forms wherever the status code matters (401 refresh, 204 no-content). A request that never reached the server throws `HttpTransportError`, which is what distinguishes "offline" from "server said no". `find_header` does case-insensitive response-header lookup (used for `Retry-After`).
- `pkce.cpp` / `auth.cpp` / `callback_server.cpp` — OAuth Authorization Code + PKCE. `auth.cpp` builds the authorize URL (scope list lives there) and exchanges/refreshes tokens; `callback_server.cpp` is a blocking single-shot socket listener on port 8888 that validates the `state` param.
- `token_store.cpp` — persists only the refresh token to `~/.config/spotfetch/auth.json`. Access tokens are memory-only.
- `spotify_client.cpp` — typed Spotify Web API calls mapping JSON onto `models.hpp` structs. Holds a mutable access token (`set_access_token`) so the app can rotate it without rebuilding the client. `require_success` translates status codes into `SpotifyAuthError` (401/403), `SpotifyRateLimitError` (429, carrying `Retry-After`), or `SpotifyNetworkError` — callers branch on the type, never on message text. This layer holds no user-facing copy: an idle player returns a blank `PlaybackState` and the renderer supplies the wording.
- `config.cpp` — `~/.config/spotfetch/config.json`, written on first run by `ensure_config_exists`. Every numeric field is range-clamped with a fallback to the default; unknown/mistyped fields are ignored, never fatal. `validate_config` reports problems without mutating anything and backs `config validate`.
- `theme.cpp` — the color table. `resolve_theme(name)` never throws; unknown names fall back to `spotify`, and `NO_COLOR`/`TERM=dumb` force `mono`. Colors are truecolor `Color::RGB`. `resolve_ansi_theme` returns raw escape strings for the plain-stdout paths, which also go empty when stdout is not a TTY.
- `renderer.cpp` — pure view. `build_dashboard(state, config, theme, width)` returns an FTXUI `Element`; `print_static_output` / `print_compact_output` are the non-TUI paths. No API calls or state mutation here. The dashboard is a centered fixed-width block of titled rounded panels (`panel()` wraps FTXUI's `window`), two columns at Wide and stacked below. `layout_for()` picks Narrow/Medium/Wide from terminal width, or forces a tier from `config.layout`. Design rules: sentence case, explicit `theme.muted` instead of bare `dim`, accent reserved for the logo glyph, progress fill, active toggles, and selections. Panel children must set their own colors — the border color is inherited otherwise. Overlays go through `build_overlay`, which needs both `clear_under` and a `theme.surface` fill to sit on top of the panels cleanly.
- `app.cpp` — everything else: arg parsing, login/logout flows, and the TUI runtime.

### Concurrency model (the part that matters)

`run_dashboard` in `src/app.cpp` runs two threads over a single shared `AppState`:

- **UI thread** — `screen.Loop()`. The `Renderer` and `CatchEvent` closures take `state_mutex`, and event handlers only *enqueue* `PlayerCommand`s onto `CommandQueue`. Never do network I/O on this thread.
- **Worker thread** — one loop driving three independent deadlines (animation frame, 1s local progress tick, API refresh at `playback_refresh_seconds`), draining the command queue in between. It mutates `AppState` under `state_mutex`, then calls `screen.PostEvent(Event::Custom)` to force a redraw.

Worker exceptions are captured into an `exception_ptr`, the loop exits, and they are rethrown after `worker.join()` — so errors surface after the terminal is restored, not as garbled output mid-render. Preserve that pattern when adding worker code. Expired credentials use the same shape: the worker sets an `auth_expired` flag, and `run_dashboard` throws `AuthExpiredError` after the join.

That path is for *fatal* errors only. A failed API refresh must not tear the dashboard down — the refresh block catches per-type: transport failures set `state.offline` (renderer shows a warning and mutes the locally-ticked progress bar, which is no longer authoritative), a 429 backs off by `Retry-After`, and a 401 triggers one forced token refresh before it is treated as fatal.

Token refresh happens on the worker: it tracks an expiry deadline (`expires_in - 60s`) and calls `refresh_access_token` + `spotify.set_access_token`.

Adding a new user action means touching all of: `PlayerCommandType` (`command_queue.hpp`) → key binding in the `CatchEvent` handler → command handler in the worker loop → a `SpotifyClient` method.

The search overlay (`/`) is a hand-rolled text field, not an FTXUI `Input` component — that keeps the whole UI inside the single `Renderer`/`CatchEvent` pair and all state under `state_mutex`. Its branch in `CatchEvent` comes first and swallows every key, so player shortcuts cannot fire mid-typing; backspace goes through `pop_utf8_character` so multi-byte glyphs are removed whole. Enter searches, then plays the highlighted result on a second press. The worker discards search results whose query no longer matches `state.search_query`, so stale in-flight responses do not overwrite newer typing.

## Conventions

Style is distinctive and consistent: one parameter per line on multi-arg signatures, blank lines between logical blocks, file-local helpers in anonymous namespaces. Match it. Headers use `#pragma once`. Plain structs for data, no getters.
