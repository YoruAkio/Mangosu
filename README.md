# mangosu

Native Wayland overlay for osu! that reads live data from
[tosu](https://github.com/tosuapp/tosu). It draws the current beatmap at the
top center of the screen and a hit counter, pp and progress panel on the lower
right. Both surfaces are click-through layers, so they can be captured by OBS
with a normal screen capture.

## Features

- Now playing line: `artist - title [ difficulty ] ( stars★ )`, plain text,
  no background panel.
- Stats panel: white great / ok / meh / miss counters on the left, each with a
  short colored accent bar underneath, a large pp number with a smaller `pp`
  suffix on the right, and a progress bar under the hit counters only.
- Counters and pp are odometer style: digits roll up when a value grows, down
  when it shrinks, and retarget smoothly during fast updates. The panel keeps a
  fixed size; the pp number is right-aligned so new digits grow to the left.
- Uses the bundled [Allo](https://allo.joshpuckett.me) font for the now playing
  line and [Poppins](https://fonts.google.com/specimen/Poppins) for the stats,
  loaded at startup through fontconfig, with a system font fallback.
- Reads the tosu v2 WebSocket API (`/websocket/v2`), reconnects automatically.
- Panels hide when no beatmap is loaded.
- Honors the output scale, bundled wayland protocol is used for layer-shell.
- No browser, no OBS plugin, no Electron.

## Requirements

- A compositor that supports the `wlr-layer-shell` protocol (mango, sway,
  hyprland, river, ...).
- tosu running with its WebSocket server enabled (default
  `127.0.0.1:24050`).
- Build tools: meson, ninja, wayland-scanner, a C++20 compiler.
- Libraries: wayland-client, cairo, pangocairo, fontconfig.

## Build

```bash
meson setup build
meson compile -C build
```

Run it:

```bash
./build/mangosu
```

## Options

| Option | Description | Default |
| --- | --- | --- |
| `-u, --url URL` | tosu address, `host:port` or a full `ws://` URL | `ws://127.0.0.1:24050/websocket/v2` |
| `-F, --font FAMILY` | now playing font family | `Allo` |
| `-b, --background COLOR` | panel color as `#RRGGBB` or `#RRGGBBAA` | `#0B0C12E6` |
| `-m, --margin PX` | distance from the screen edges | `24` |
| `-p, --position FRAC` | vertical center of the stats panel, 0 to 1 | `0.75` |
| `-s, --scale FACTOR` | extra UI scale multiplier | `1.0` |
| `-h, --help` | print usage | |

Examples:

```bash
# a slightly higher stats panel
./build/mangosu -p 0.72

# bigger text for a 1440p recording
./build/mangosu -s 1.3 -m 32
```

## Layout

- The now playing line is anchored to the top edge, centered horizontally and
  ellipsized when it gets too long. Plain text with no panel.
- The stats panel is anchored to the top right corner. Its center is placed at
  `--position` of the output height and clamped so it stays on screen. The four
  white hit counters sit in fixed columns with colored accent bars underneath,
  the pp number and its smaller suffix are pinned to the right edge, and the
  progress bar spans only the hit counters. Counters, pp and progress bar share
  one vertically centred content band; nothing reflows as values change.
- The progress bar shows the current position in the song, using
  `beatmap.time.live` and the map length from tosu.
- While no play is running, the pp value falls back to the FC pp reported by
  tosu.

## Source layout

```text
src/
├── main.cpp                  Entry point
├── app.cpp, app.h            Event loop and panel wiring
├── config.cpp, config.h      Command line options
├── overlay/                  Layer surface panels and their layout
├── render/                   Cairo/pango painter, theme, fonts, rolling digits
├── tosu/                     WebSocket client and payload parsing
├── util/                     Number formatting
└── wayland/                  Registry, outputs, shm buffers and layer shell
assets/fonts/                 Allo 1.2.4 (SIL OFL 1.1) used by the overlay
protocols/                    Vendored wlr-layer-shell and xdg-shell XML
vendor/nlohmann/json.hpp      JSON parser used by the tosu client
```

`vendor/nlohmann/json.hpp` is [nlohmann/json](https://github.com/nlohmann/json)
v3.12.0, MIT licensed. The Allo fonts are by Josh Puckett and licensed under
the SIL Open Font License 1.1; see `assets/fonts/OFL.txt`.
