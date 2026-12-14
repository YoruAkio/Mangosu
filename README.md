# mangosu

Native Wayland overlay for osu! that reads live data from
[tosu](https://github.com/tosuapp/tosu). It draws the current beatmap near the
top centre of the screen and a hit counter, pp and progress panel on the lower
right. Both panels can be moved and resized from the config. Both surfaces are
click-through layers, so they can be captured by OBS with a normal screen
capture.

## Features

- Now playing line: `artist - title [ difficulty ] ( stars★ )`, plain text,
  no background panel. Position and font size come from the config.
- Stats panel: white great / ok / meh / miss counters on the left, each with a
  short colored accent bar underneath, a large pp number with a smaller `pp`
  suffix on the right, and a progress bar under the hit counters only. Slider
  breaks are available as an optional extra counter, hidden by default.
- Hit counters can be toggled in the config file; hidden counters are removed
  and the remaining columns close up automatically.
- Both panels can be moved with normalised `x` / `y` coordinates. Hit, pp,
  suffix and title fonts, panel padding and corner radius are configurable.
- Counters and pp are odometer style: digits roll up when a value grows, down
  when it shrinks, and retarget smoothly during fast updates. The panel keeps a
  fixed size; the pp number is right-aligned so new digits grow to the left.
- Uses the bundled [Allo](https://allo.joshpuckett.me) font for the now playing
  line and [Poppins](https://fonts.google.com/specimen/Poppins) for the stats,
  loaded at startup through fontconfig, with a system font fallback.
- Reads the tosu v2 WebSocket API (`/websocket/v2`), reconnects automatically.
- Config lives in `~/.config/mangosu/mangosu.toml` and is reloaded while
  mangosu is running.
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
| `-c, --config PATH` | configuration file | `~/.config/mangosu/mangosu.toml` |
| `-u, --url URL` | tosu address, `host:port` or a full `ws://` URL | `ws://127.0.0.1:24050/websocket/v2` |
| `-F, --font FAMILY` | now playing font family | `Allo` |
| `-b, --background COLOR` | panel color as `#RRGGBB` or `#RRGGBBAA` | `#0B0C12E6` |
| `-m, --margin PX` | minimum distance from the screen edges | `24` |
| `-p, --position FRAC` | vertical center of the stats panel, 0 to 1 | `0.75` |
| `-s, --scale FACTOR` | multiplier applied to every font and panel size | `1.0` |
| `-h, --help` | print usage | |

Examples:

```bash
# a slightly higher stats panel
./build/mangosu -p 0.72

# bigger text for a 1440p recording
./build/mangosu -s 1.3 -m 32

# use a config somewhere else
./build/mangosu -c ~/.config/mangosu/mangosu.toml
```

## Configuration

On first run mangosu creates `~/.config/mangosu/mangosu.toml`, or
`$XDG_CONFIG_HOME/mangosu/mangosu.toml` when `XDG_CONFIG_HOME` is set. Use
`-c PATH` to load a file from somewhere else; a missing file is created with
the defaults there too. Command line options override values from the file.

An older `mangosu.toml` sitting next to the executable is migrated to the
config directory automatically, so rebuilding or wiping `build/` no longer
loses the configuration.

```toml
url = "ws://127.0.0.1:24050/websocket/v2"
font = "Allo"
background = "#0B0C12E6"
margin = 24
scale = 1.0

[now_playing]
# centre of the title on screen, 0 = left/top edge, 1 = right/bottom edge
x = 0.0
y = 0.12
font_size = 22

[stats]
# centre of the stats panel; values are clamped so the panel stays on screen
x = 1.0
y = 0.75
hit_font_size = 20
pp_font_size = 40
pp_suffix_font_size = 30
padding_x = 12
padding_y = 10
radius = 16

[hits]
great = true        # 300
ok = true           # 100
meh = true          # 50
miss = true         # 0
slider_break = false
```

`x` and `y` place the centre of each panel at that fraction of the output.
The defaults put the title at the top left, just below osu's retries counter,
and the stats panel at the right edge, vertically at 75%. The `margin` value is
the minimum gap kept between a panel and the screen edge. `scale` multiplies
all configured sizes, so it can be used for a quick global resize on top of the
per-font values. The stats panel sizes itself from its content, fonts and
padding.

The file is checked every 250 ms while mangosu runs; saving a valid change
applies it without a restart. Hidden hit counters are removed from the panel
and the remaining columns close up automatically.

Older configs with a top-level `position = 0.75` still work; it is used as the
stats panel's `y` when `[stats] y` is absent.

## Layout

- The now playing line sits at its configured `[now_playing]` position, by
  default at the top left below osu's retries counter, and is ellipsized when it
  gets too long. Plain text with no panel.
- The stats panel is centered at its configured `[stats]` position. Visible
  white hit counters sit in fixed columns with colored accent bars underneath,
  the pp number and its smaller suffix are pinned to the right edge, and the
  progress bar spans only the hit counters. Counters, pp and progress bar share
  one vertically centred content band; hiding a counter closes its column up
  and nothing reflows as values change.
- The progress bar shows the current position in the song, using
  `beatmap.time.live` and the map length from tosu.
- While no play is running, the pp value falls back to the FC pp reported by
  tosu.

## Source layout

```text
src/
├── main.cpp                  Entry point
├── app.cpp, app.h            Event loop, config reload and panel wiring
├── config.cpp, config.h      TOML config and command line options
├── overlay/                  Layer surface panels and their layout
├── render/                   Cairo/pango painter, theme, fonts, rolling digits
├── tosu/                     WebSocket client and payload parsing
├── util/                     Number formatting
└── wayland/                  Registry, outputs, shm buffers and layer shell
assets/fonts/                 Allo and Poppins fonts (SIL OFL 1.1)
protocols/                    Vendored wlr-layer-shell and xdg-shell XML
vendor/nlohmann/json.hpp      JSON parser used by the tosu client
vendor/toml++/toml.hpp        TOML parser used by the config loader
```

`vendor/nlohmann/json.hpp` is [nlohmann/json](https://github.com/nlohmann/json)
v3.12.0, MIT licensed. `vendor/toml++/toml.hpp` is
[toml++](https://github.com/marzer/tomlplusplus) v3.5.1, MIT licensed; see
`vendor/toml++/LICENSE`. The Allo fonts are by Josh Puckett and licensed under
the SIL Open Font License 1.1; see `assets/fonts/OFL.txt`. Poppins is licensed
under the SIL Open Font License 1.1; see `assets/fonts/OFL-Poppins.txt`.
