## Product, UX, and Engineering Plan

**Project type:** Open-source C++ terminal application  
**Primary inspiration:** Fastfetch-style information presentation  
**Core integration:** Spotify Web API  
**UI framework:** FTXUI  
**Status:** Functional prototype moving toward a polished v1.0  
**Target platforms:** macOS first, then Linux and Windows

---

# 1. Executive Summary

Spotfetch is a live Spotify dashboard for the terminal.

It should feel like a music-focused version of Fastfetch: fast to launch, visually distinctive, highly configurable, readable at a glance, and useful without becoming a full desktop Spotify clone.

The finished application should allow a user to:

- Sign in through Spotify using OAuth with PKCE
- Restore their login automatically on future launches
- View their Spotify profile
- View their currently playing song
- Watch playback progress update in real time
- View top tracks
- See the active playback device
- See volume, shuffle, repeat, and playback state
- Pause, resume, skip, rewind, seek, and adjust volume using keyboard controls
- Use a polished animated FTXUI interface
- Run a one-shot static mode similar to Fastfetch
- Configure layout, theme, modules, refresh rate, and behaviour
- Install Spotfetch as a normal terminal command

Spotfetch should remain focused. It is not intended to replace Spotify’s full desktop application. Its purpose is to provide a fast, attractive, terminal-native dashboard and control surface.

---

# 2. Current Project State

The prototype already has a strong technical foundation.

## 2.1 Implemented

- C++20 project
- CMake build system
- Separate `include/` and `src/` directories
- libcurl HTTP client
- GET requests with custom headers
- Form-encoded POST requests
- JSON parsing with `nlohmann/json`
- Spotify OAuth Authorization Code flow with PKCE
- PKCE verifier generation
- SHA-256 challenge generation using OpenSSL
- Local callback server on `127.0.0.1`
- Browser-based Spotify login
- Access-token exchange
- Refresh-token storage
- Login restoration
- Automatic access-token refresh
- Spotify profile retrieval
- Spotify top-track retrieval
- Spotify currently-playing retrieval
- Live playback progress updates
- CLI commands:
  - `spotfetch`
  - `spotfetch login`
  - `spotfetch logout`
  - `spotfetch --help`
  - `spotfetch --version`
- Initial FTXUI integration
- Background update thread
- FTXUI custom-event redraws

## 2.2 Current limitations

- `main.cpp` still owns too much application logic
- Playback information is forced into the existing `Track` structure
- Playback controls are not implemented
- Active device information is not displayed
- Volume, shuffle, and repeat state are not displayed
- The UI design is still early
- The animation system is not implemented
- No user configuration file exists
- No compact or static mode exists
- No album-art preview exists
- No automated tests exist
- No proper installation or packaging workflow exists
- Cross-platform browser launching and socket behaviour need testing
- Error messages are functional but not yet polished
- The project name may need a public branding review before release

---

# 3. Product Vision

Spotfetch should answer this question:

> “What is happening on my Spotify account right now, and can I control it, without leaving my terminal?”

The application should feel:

- Fast
- Minimal
- Responsive
- Intentional
- Terminal-native
- Technically impressive
- Easy to understand
- Easy to configure
- Reliable during long sessions

The project should be strong enough to demonstrate:

- Modern C++
- Networking
- Authentication
- API integration
- JSON parsing
- Multithreading
- Event-driven UI
- State management
- Terminal rendering
- Error handling
- Packaging
- Open-source engineering practices

---

# 4. Product Principles

## 4.1 Fast startup

A returning user should not be sent through browser login every time.

Expected startup flow:

```text
spotfetch
→ load refresh token
→ obtain fresh access token
→ fetch initial data
→ render dashboard

The login process should only occur when:

No saved refresh token exists
The refresh token is invalid
The user explicitly runs spotfetch login
The user previously ran spotfetch logout
4.2 Useful at a glance

The main screen should immediately reveal:

Account
Current song
Artist
Playback position
Play/pause state
Device
Volume
Shuffle
Repeat
Top tracks

Secondary information should not overpower the current song.

4.3 Smooth, not noisy

The dashboard should visually update in place.

It should not:

Print a new dashboard every second
Clear the terminal using shell commands every frame
Flicker unnecessarily
Make an API request every animation frame
Freeze during playback-control requests
4.4 Configurable, but sensible by default

A user should be able to change modules and styling later, but the default layout must already look polished.

4.5 Honest data presentation

Spotfetch must not label affinity-based top-track results as exact play counts.

Avoid claims such as:

FEIN — 67 plays

unless Spotfetch has independently recorded and calculated those plays.

Use:

Top Tracks
1. FEIN — Travis Scott
4.6 Terminal-native behaviour

Controls should follow common terminal conventions:

q to quit
? for help
arrow keys for movement or seeking
keyboard-first interaction
no mouse dependency
readable output at different terminal widths
5. Target User Experience
5.1 Default interactive mode

Command:

spotfetch

Behaviour:

Restore login
Load profile
Load top tracks
Load playback state
Open fullscreen FTXUI interface
Update progress locally
Refresh Spotify state periodically
Accept keyboard controls
Refresh access token before expiry
Exit cleanly with q, Esc, or Ctrl+C
5.2 Login mode
spotfetch login

Behaviour:

Remove existing saved authentication
Generate PKCE verifier and challenge
Open Spotify authorization page
Wait for callback
Exchange authorization code
Save refresh token
Confirm success
Exit
5.3 Logout mode
spotfetch logout

Behaviour:

Delete local authentication file
Confirm logout
Exit
5.4 Static mode

Planned:

spotfetch --static

Behaviour:

Fetch once
Render once
Exit immediately
No controls
No animation
Suitable for:
shell startup
screenshots
scripts
terminal dashboards
dotfile setups

This mode most closely matches traditional Fastfetch behaviour.

5.5 Compact mode

Planned:

spotfetch --compact

Possible output:

Spotfetch @ getprospectly
▶ Pulling Up — Twin S
1:44 / 2:57  ████████████░░░░
Device: Angad’s MacBook · Volume: 74%
6. Proposed Default Layout
╭────────────────────────────────────────────────────────────────────╮
│ SPOTFETCH                                            @getprospectly │
├──────────────────────┬─────────────────────────────────────────────┤
│      ▂ ▅ ▇ ▃ ▆       │  NOW PLAYING                                │
│      ▆ ▃ █ ▅ ▂       │  Pulling Up                                 │
│      ▃ ▇ ▅ ▂ ▆       │  Twin S · Album                             │
│                      │                                             │
│    PLAYING • 1:44    │  ████████████████░░░░░░  1:44 / 2:57       │
├──────────────────────┴─────────────────────────────────────────────┤
│ DEVICE  Angad’s MacBook     VOLUME  74%     SHUFFLE ON   REPEAT OFF│
├────────────────────────────────────────────────────────────────────┤
│ TOP TRACKS                                                         │
│ 01  FEIN                                      Travis Scott         │
│ 02  Nights Like This                          The Kid LAROI         │
│ 03  Timeless                                  The Weeknd           │
├────────────────────────────────────────────────────────────────────┤
│ Space Play/Pause · B Previous · N Next · ←/→ Seek · ? Help · Q Quit│
╰────────────────────────────────────────────────────────────────────╯
7. Visual Design System
7.1 Colour usage

Use colour with restraint.

Primary accent

Spotify green should be used for:

Active playback status
Progress gauge
Selected controls
Success notifications
Active shuffle/repeat indicators
Main Spotfetch title accent
Primary text

Use normal terminal foreground colour for:

Track name
Headings
Device name
Important values
Secondary text

Use dimmed text for:

Artist name
Album name
Spotify ID
Help text
Inactive statuses
Timestamps
Minor labels
Errors

Use red only for:

Failed authentication
Failed API request
Invalid configuration
No available playback device
Permission errors
Warnings

Use yellow for:

Rate-limit delays
Expiring authentication
Missing optional information
No top-track history
7.2 Borders

Avoid placing every small section in its own thick box.

Recommended:

One main outer border
One divider beneath the header
One divider around the playback area
One divider before top tracks
Minimal internal borders
7.3 Typography hierarchy

Use FTXUI decorators consistently:

bold for major headings and track names
dim for metadata
center only for empty states or overlays
Avoid excessive uppercase
Use fixed label widths where useful
7.4 Spacing
One blank line between major sections
Consistent padding inside boxes
Avoid cramming labels and values together
Keep keyboard hints on one line when width allows
7.5 Responsive layouts
Wide terminal

Show:

Animation or album art
Playback details
Device row
Top tracks
Full control hints
Account details
Medium terminal

Hide:

Spotify ID
Album name if necessary
Long control descriptions
Narrow terminal

Use vertical layout:

SPOTFETCH
@getprospectly

▶ Pulling Up
Twin S

██████████░░░░
1:44 / 2:57

Device: MacBook
Volume: 74%

Top Tracks
1. FEIN
2. Timeless

Q Quit · ? Help
8. Animation System
8.1 v1 animation choice

Use an animated decorative equalizer.

Example frames:

▂ ▅ ▇ ▃ ▆
▆ ▃ █ ▅ ▂
▃ ▇ ▅ ▂ ▆

The equalizer is decorative. It should not be marketed as a real audio-frequency visualiser because Spotify playback-state data does not provide live audio amplitude information.

8.2 Behaviour by playback state
Playing
Animate continuously
Use brighter accent colour
Update every 100–150 milliseconds
Paused
Freeze animation
Use a low static frame
Dim the colour
Show PAUSED
Nothing playing
Show static Spotfetch glyph
Show Nothing currently playing
Hide progress animation
Keep controls available where meaningful
Loading
Show a subtle spinner or pulsing indicator
Do not block the FTXUI event loop
8.3 Suggested animation data
const std::vector<std::vector<int>> equalizer_frames{
    {1, 3, 5, 2, 4},
    {2, 5, 3, 4, 1},
    {4, 2, 5, 1, 3},
    {3, 4, 1, 5, 2},
    {5, 1, 4, 3, 2}
};

Mapping:

1 → ▁
2 → ▂
3 → ▄
4 → ▆
5 → █
8.4 Timing model

Use separate timing responsibilities:

Task	Suggested interval
Animation frame	100–150 ms
Local progress increment	1 second
Playback-state API refresh	4–5 seconds
Top-track refresh	Once on startup
Profile refresh	Once on startup
Access-token refresh	60 seconds before expiry
8.5 FTXUI redraw model

The updater thread should:

Update state
Lock shared state briefly
Post Event::Custom
Let the FTXUI thread perform rendering

Do not render directly from the updater thread.

9. Playback Controls
9.1 Target controls
Key	Action
Space	Play or pause
n	Next track
b	Previous track
Left	Seek backward 10 seconds
Right	Seek forward 10 seconds
+ or =	Increase volume by 5%
-	Decrease volume by 5%
s	Toggle shuffle
r	Cycle repeat mode
d	Select playback device
/	Search tracks
?	Open help overlay
q	Quit
Esc	Close overlay or quit
9.2 Required authorization scopes

Playback-control work should request the permissions needed for:

Reading playback state
Reading currently playing state
Modifying playback state
Reading top tracks
Reading user profile

After changing scopes, users must log in again:

spotfetch login
9.3 Control method design

Add methods to SpotifyClient:

PlaybackState get_playback_state();

void resume();
void pause();

void next_track();
void previous_track();

void seek(int position_seconds);
void set_volume(int volume_percent);

void set_shuffle(bool enabled);
void set_repeat_mode(const std::string& mode);

Later:

std::vector<Device> get_devices();
void transfer_playback(const std::string& device_id);
9.4 Do not block the UI thread

Bad design:

Key pressed
→ event handler performs HTTP request
→ interface freezes until request completes

Correct design:

Key pressed
→ enqueue command
→ worker thread executes request
→ refresh playback state
→ post redraw event
9.5 Command queue

Suggested enum:

enum class PlayerCommandType {
    TogglePlayback,
    Next,
    Previous,
    SeekRelative,
    SetVolume,
    ToggleShuffle,
    CycleRepeat,
    TransferDevice
};

Suggested command:

struct PlayerCommand {
    PlayerCommandType type;
    int value = 0;
    std::string text;
};

Suggested queue members:

std::queue<PlayerCommand> command_queue;
std::mutex command_mutex;
std::condition_variable command_available;
9.6 Optimistic UI updates

For responsive controls:

Immediately update the local state
Send the Spotify request in the worker
Fetch authoritative state afterward
Correct any mismatch

Example:

User presses Space
→ UI instantly changes to PAUSED
→ pause request is sent
→ playback state is fetched
→ UI is corrected if request failed
9.7 Notifications

Show temporary messages:

✓ Playback paused
✓ Skipped to next track
✓ Volume set to 75%
✓ Shuffle enabled
⚠ No active Spotify device
✕ Spotify request failed

Recommended lifetime:

2–3 seconds
Replace previous notification
Colour by severity
10. Album Art
10.1 Recommendation

Do not make album art a v1.0 blocker.

Implement controls, animation, responsiveness, and configuration first.

10.2 Portable option

Use an ANSI or Unicode approximation:

Spotify image URL
→ download image
→ decode RGB pixels
→ resize
→ convert pixels into coloured terminal cells
→ render beside playback details

Unicode half-block approach:

▀

Each terminal cell can represent:

Foreground colour for top pixel
Background colour for bottom pixel

This effectively doubles vertical image resolution.

10.3 Terminal-specific option

Possible future support:

iTerm2 inline images
Kitty graphics protocol
Sixel terminals

These should be optional because they are not portable.

10.4 Caching

Store artwork cache under:

~/.cache/spotfetch/

Cache key options:

Spotify track ID
Album ID
Hash of artwork URL

Only download artwork when the URL changes.

10.5 Layout behaviour

Wide mode:

[ album art ] [ track details ]

Compact mode:

Hide image
Use equalizer animation instead
10.6 Image handling requirements

Potential dependencies:

stb_image for decoding
Custom nearest-neighbour or bilinear resize
Existing libcurl client for downloading
11. Data Model Refactor

The current Track model is doing too much.

11.1 Track
struct Track {
    std::string id;
    std::string uri;

    std::string name;
    std::string artist;
    std::string album;

    int duration_seconds = 0;

    std::string album_art_url;
};

Remove:

plays
progress_seconds
is_playing

Those belong to playback state, not the track itself.

11.2 UserProfile
struct UserProfile {
    std::string display_name;
    std::string id;
    int followers = 0;
};

Possible future fields:

std::string product;
std::string country;
std::string image_url;
11.3 Device
struct Device {
    std::string id;
    std::string name;
    std::string type;

    int volume_percent = 0;

    bool is_active = false;
    bool is_private_session = false;
    bool is_restricted = false;
};
11.4 Repeat mode

Prefer an enum:

enum class RepeatMode {
    Off,
    Context,
    Track
};
11.5 PlaybackState
struct PlaybackState {
    Track track;
    Device device;

    int progress_seconds = 0;

    bool is_playing = false;
    bool shuffle_enabled = false;

    RepeatMode repeat_mode =
        RepeatMode::Off;

    bool has_active_playback = false;
};
11.6 AppState
struct AppState {
    UserProfile profile;
    PlaybackState playback;
    std::vector<Track> top_tracks;

    int animation_frame = 0;

    bool loading = false;
    bool running = true;
    bool help_visible = false;
    bool device_picker_visible = false;

    std::string notification;
    NotificationType notification_type;
};
11.7 Thread-safe state

Option A:

std::mutex state_mutex;
AppState state;

Option B:

Create an AppStateStore abstraction later.

For v1, a mutex is sufficient if lock duration remains short.

12. Architecture Refactor
12.1 Target file structure
spotfetch/
├── CMakeLists.txt
├── README.md
├── LICENSE
├── .gitignore
├── include/
│   ├── app.hpp
│   ├── app_state.hpp
│   ├── auth.hpp
│   ├── callback_server.hpp
│   ├── command_queue.hpp
│   ├── config.hpp
│   ├── http_client.hpp
│   ├── models.hpp
│   ├── pkce.hpp
│   ├── renderer.hpp
│   ├── spotify_client.hpp
│   └── token_store.hpp
├── src/
│   ├── app.cpp
│   ├── auth.cpp
│   ├── callback_server.cpp
│   ├── command_queue.cpp
│   ├── config.cpp
│   ├── http_client.cpp
│   ├── main.cpp
│   ├── pkce.cpp
│   ├── renderer.cpp
│   ├── spotify_client.cpp
│   └── token_store.cpp
└── tests/
    ├── auth_tests.cpp
    ├── config_tests.cpp
    ├── parser_tests.cpp
    └── renderer_tests.cpp
12.2 main.cpp

Final responsibility:

#include "app.hpp"

int main(int argc, char* argv[]) {
    return run_application(argc, argv);
}

main.cpp should not contain:

OAuth implementation
FTXUI layout code
Worker thread logic
Spotify JSON parsing
Token storage
CLI parsing details
12.3 app.cpp

Responsibilities:

Parse command
Load configuration
Resolve Client ID
Restore authentication
Create Spotify client
Initialise state
Start FTXUI screen
Start worker threads
Handle shutdown
12.4 renderer.cpp

Responsibilities:

Convert AppState into FTXUI elements
Build responsive layouts
Build overlays
Build notification bar
Render progress
Render animation

It should not:

Call Spotify
Read files
Mutate authentication
Sleep
Launch threads
12.5 spotify_client.cpp

Responsibilities:

Construct API requests
Attach authorization header
Parse Spotify JSON
Return C++ models
Expose playback-control methods

It should not:

Render UI
Print to terminal
Store tokens
Read environment variables
12.6 auth.cpp

Responsibilities:

Build authorization URL
Exchange authorization code
Refresh access token
Parse token responses
12.7 token_store.cpp

Responsibilities:

Read refresh token
Save refresh token
Clear saved authentication
Restrict file permissions where supported
12.8 config.cpp

Responsibilities:

Locate config directory
Load JSON
Apply defaults
Validate values
Save generated config
13. Concurrency Design
13.1 Threads

Recommended v1 threads:

Main/UI thread
Runs FTXUI loop
Handles events
Renders interface
Enqueues commands
Playback updater thread
Refreshes playback state every few seconds
Updates local progress every second
Updates animation frame
Refreshes access token
Posts redraw events
Control worker thread
Waits for queued commands
Sends playback-control requests
Refreshes playback state
Posts notifications and redraws

These can initially be combined into one worker thread if complexity becomes excessive.

13.2 Shared data

Protect:

App state
Token response
Command queue
Current notification
Shutdown flag

Use:

std::mutex
std::atomic<bool>
std::condition_variable
std::scoped_lock
13.3 Avoiding data races

Never mutate AppState without holding the state mutex.

Example:

{
    std::scoped_lock lock(state_mutex);
    state.playback = new_playback;
}
screen.PostEvent(ftxui::Event::Custom);
13.4 Clean shutdown

When the user presses q:

Set running = false
Wake command worker
Exit FTXUI loop
Join all threads
Restore terminal state
Return success

Avoid detached threads.

14. Spotify Client Roadmap
14.1 Read methods
UserProfile get_profile();

std::vector<Track> get_top_tracks(
    std::size_t limit,
    TimeRange range
);

PlaybackState get_playback_state();

std::vector<Device> get_devices();
14.2 Write methods
void pause();
void resume();

void next_track();
void previous_track();

void seek(int position_seconds);

void set_volume(int volume_percent);

void set_shuffle(bool enabled);

void set_repeat_mode(
    RepeatMode repeat_mode
);

void transfer_playback(
    const std::string& device_id,
    bool start_playing
);
14.3 Future search methods
std::vector<Track> search_tracks(
    const std::string& query,
    std::size_t limit
);

void play_track(
    const std::string& track_uri
);
14.4 HTTP status handling

The HTTP client should eventually return a structured response:

struct HttpResponse {
    long status_code = 0;
    std::string body;
    std::vector<std::string> headers;
};

This allows Spotfetch to handle:

200 success
204 no active playback
401 expired token
403 missing permission or restricted device
404 no active device
429 rate limited
500+ Spotify service errors
14.5 Retry policy

Recommended:

Do not blindly retry all failures
Retry transient network failures
Respect rate-limit headers
Refresh token once after a 401
Do not create infinite retry loops
15. Configuration System
15.1 Config location
~/.config/spotfetch/config.json
15.2 Initial configuration
{
  "theme": "spotify",
  "animation": true,
  "animation_interval_ms": 120,
  "playback_refresh_seconds": 5,
  "top_track_count": 5,
  "top_track_range": "medium_term",
  "layout": "default",
  "controls": true,
  "show_account": true,
  "show_device": true,
  "show_top_tracks": true,
  "show_album_art": false
}
15.3 Validation

Examples:

animation_interval_ms: 50–1000
playback_refresh_seconds: 2–60
top_track_count: 1–50
layout: default, compact, minimal
theme: known built-in name
top_track_range: short_term, medium_term, long_term

Invalid values should:

Produce a clear message
Fall back safely where possible
Never crash from malformed JSON without explanation
15.4 Config CLI

Planned:

spotfetch config init
spotfetch config path
spotfetch config validate
16. CLI Design
16.1 v1 commands
spotfetch
spotfetch login
spotfetch logout
spotfetch --help
spotfetch --version
16.2 Planned commands
spotfetch --static
spotfetch --compact
spotfetch --no-animation
spotfetch --refresh 5
spotfetch --top 10
spotfetch --range short
spotfetch --json
spotfetch config init
spotfetch config path
16.3 Exit codes
Code	Meaning
0	Success
1	General error
2	Invalid command or argument
3	Authentication failure
4	Configuration failure
5	Network/API failure
17. Error States and Empty States
17.1 Nothing playing

Display:

NOTHING PLAYING

Start playback in Spotify,
then Spotfetch will update automatically.
17.2 No active device

Display:

NO ACTIVE DEVICE

Open Spotify on a device and begin playback.
17.3 No top tracks

Display:

No top-track history is available yet.
Listen for a while and check again later.
17.4 Authentication expired

Behaviour:

Attempt refresh
If refresh fails:
clear saved auth
exit FTXUI cleanly
explain how to run spotfetch login
17.5 Missing Client ID

Display:

SPOTIFY_CLIENT_ID is not set.

Set it with:
export SPOTIFY_CLIENT_ID="your-client-id"

Future improvement:

Store Client ID in config instead of requiring an environment variable.

17.6 Network unavailable

Display non-destructive warning:

⚠ Unable to reach Spotify. Retrying…

Keep local playback progress moving briefly, but stop pretending it is authoritative after a reasonable timeout.

18. Security
18.1 Never store a Client Secret

Spotfetch is an open-source desktop CLI.

Use PKCE.

Do not embed:

Client Secret
Personal access token
Refresh token in source code
Tokens in README examples
Tokens in logs
18.2 Refresh-token storage

Current location:

~/.config/spotfetch/auth.json

Requirements:

Owner-only file permissions where available
Never print refresh token
Never include auth file in repository
Clear token on logout
Replace stored token if Spotify rotates it
18.3 Future keychain support

Preferred future storage:

macOS Keychain
Windows Credential Manager
Linux Secret Service

Plaintext file storage can remain a fallback.

18.4 OAuth state parameter

Add a random OAuth state value.

Flow:

Generate random state
Add it to authorization URL
Save it in memory
Extract callback state
Compare values
Reject mismatches

This protects the callback flow from request confusion.

19. Testing Strategy
19.1 Unit tests
PKCE
Verifier length validation
Allowed verifier characters
Known verifier-to-challenge test vector
Base64 URL-safe output
No = padding
JSON parsing
Valid profile response
Null display name
Empty followers
Valid playback response
No item
Podcast episode
Empty top tracks
Missing artist
Malformed JSON
Configuration
Defaults
Missing file
Valid overrides
Invalid values
Malformed JSON
Token storage
Save
Load
Clear
Empty token rejection
Corrupt auth file
19.2 Integration tests

Use mocked HTTP responses for:

Successful token exchange
Token refresh
204 no playback
401 expired token
403 restricted action
429 rate limiting
500 server failure
19.3 Manual tests
Authentication
First login
Returning login
Logout
Invalid refresh token
Changed scopes
Browser closed before approval
Playback
Playing
Paused
Song skipped
Seeking
Volume change
Shuffle
Repeat
Switching device
No active device
Terminal
Narrow width
Wide width
Resize while running
q
Esc
Ctrl+C
SSH terminal
macOS Terminal
iTerm2
VS Code integrated terminal
20. Performance Requirements
20.1 API usage

Do not poll every animation frame.

Recommended:

Animation: local only
Progress: local estimate
Playback API: every 5 seconds
Top tracks: startup only
Profile: startup only
20.2 Lock duration

Do not hold the state mutex while:

Making HTTP requests
Parsing large JSON
Sleeping
Writing files

Correct:

PlaybackState playback =
    spotify.get_playback_state();

{
    std::scoped_lock lock(state_mutex);
    state.playback = std::move(playback);
}
20.3 Rendering

Renderer should receive state and produce elements.

It should not perform expensive work such as:

Network calls
File reads
Image decoding every frame
JSON parsing every frame
21. Release Packaging
21.1 Development command

During development:

cmake -S . -B build \
  -DOPENSSL_ROOT_DIR=/opt/homebrew/opt/openssl@3

cmake --build build

./build/spotfetch
21.2 CMake installation

Add:

install(
    TARGETS spotfetch
    RUNTIME DESTINATION bin
)

Install locally:

cmake --install build --prefix "$HOME/.local"
21.3 Homebrew

Future:

brew install spotfetch

A Homebrew formula should:

Download a tagged release
Build with CMake
Resolve dependencies
Install the binary
Run a version test
21.4 Release assets

Potential GitHub release assets:

macOS Apple Silicon binary
macOS Intel binary
Linux x86_64 binary
Source archive
Checksums
21.5 Documentation

README should include:

Screenshot or terminal recording
Feature list
Spotify setup
Client ID setup
Build dependencies
Build commands
Controls
Configuration
Troubleshooting
Privacy and token storage
Contribution guide
22. Roadmap
Phase 1 — Foundation

Status: mostly complete

 C++20 project
 CMake
 libcurl
 JSON parsing
 OAuth PKCE
 Callback server
 Token exchange
 Refresh-token storage
 Login restoration
 Automatic access-token refresh
 Profile
 Top tracks
 Currently playing
 Live progress
 CLI basics
 Initial FTXUI integration
Phase 2 — Architecture cleanup
 Add AppState
 Add PlaybackState
 Add Device
 Remove playback fields from Track
 Move app logic out of main.cpp
 Remove mock data
 Return structured HTTP responses
 Add OAuth state validation
Phase 3 — Finished FTXUI dashboard
 Responsive layout
 Header
 Playback panel
 Device/status row
 Top-track panel
 Footer controls
 Empty states
 Notifications
 Help overlay
 Animated equalizer
 Resize handling
Phase 4 — Playback controls
 Pause
 Resume
 Next
 Previous
 Seek backward
 Seek forward
 Volume
 Shuffle
 Repeat
 Device list
 Device transfer
 Command worker queue
Phase 5 — Configuration and Fastfetch-style modes
 Config file
 Static mode
 Compact mode
 No-animation mode
 Theme support
 Module selection
 Refresh interval
 Top-track count
 Time range
 JSON output
Phase 6 — Quality
 Unit tests
 Integration tests
 Cross-platform browser launch
 Cross-platform callback server review
 Better errors
 Rate-limit handling
 Logging
 CI
 Formatting and linting
 Sanitizer builds
Phase 7 — Release
 README
 Demo GIF
 License
 Contributing guide
 CMake install
 Tagged release
 Homebrew formula
 Linux release
 Windows review
 v1.0.0
Phase 8 — Post-v1
 Album art
 Image caching
 Track search
 Play selected result
 Queue display
 Recently played
 Top artists
 Theme marketplace
 Keychain storage
 Plugin/module system
23. Immediate Implementation Plan

This is the recommended order from the current project state.

Step 1: Refactor the data models

Create:

Track
Device
PlaybackState
AppState
RepeatMode

Remove playback-specific state from Track.

Step 2: Replace currently-playing with playback-state retrieval

Return:

Current track
Progress
Is playing
Device
Volume
Shuffle
Repeat
Step 3: Move application logic out of main.cpp

Create:

include/app.hpp
src/app.cpp

Make main.cpp minimal.

Step 4: Finalise the FTXUI layout

Build:

Header
Equalizer panel
Playback information
Progress gauge
Device row
Top tracks
Footer
Step 5: Add animation

Add animation_frame to state.

Update it on a local timer.

Step 6: Add basic controls

Implement first:

Space
n
b
q
?
Step 7: Add worker command queue

Move control HTTP calls off the UI thread.

Step 8: Add advanced controls
Seek
Volume
Shuffle
Repeat
Device picker
Step 9: Add configuration

Start with JSON and defaults.

Step 10: Add static mode

Allow Spotfetch to function like actual Fastfetch.

Step 11: Test and package
Tests
README
Screenshots
Local installation
Tagged release
24. Definition of Done for v1.0

Spotfetch v1.0 is complete when:

A new user can follow the README and build it
Login works through PKCE
Login persists safely
Access tokens refresh automatically
Dashboard renders through FTXUI without flicker
Current track updates correctly
Progress updates smoothly
Paused and empty states work
Top tracks display honestly
Device, volume, shuffle, and repeat display
Play/pause, next, previous, seeking, volume, shuffle, and repeat controls work
Controls do not freeze the UI
q, Esc, and Ctrl+C exit cleanly
Static mode prints once and exits
Configuration loads safely
No mock data remains
No secrets are committed
Core parsers have tests
Build instructions are documented
The binary can be installed as spotfetch
A tagged GitHub release exists
25. Senior Engineering Recommendation

Do not attempt album art immediately.

The highest-value sequence is:

Refactor state
Finish playback-state model
Finish FTXUI layout
Add animation
Add play/pause, next, and previous
Add command worker queue
Add remaining controls
Add configuration
Add static mode
Add tests and release packaging
Add album art after v1.0

This order produces a complete, polished product faster and avoids spending too much time on image decoding before the core architecture is stable.