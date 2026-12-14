<div align="center">

# Mangosu

<strong>Native Wayland overlay for <em>osu!</em> with live tosu stats, pp, and now playing info.</strong>

  <p>
    <a href="https://github.com/YoruAkio/Mangosu/releases/latest">
      <img src="https://img.shields.io/github/v/release/YoruAkio/Mangosu?color=3b82f6&logo=github&label=Release" alt="Latest Release" />
    </a>
    <a href="https://github.com/YoruAkio/Mangosu/actions/workflows/release.yml">
      <img src="https://github.com/YoruAkio/Mangosu/actions/workflows/release.yml/badge.svg" alt="Release CI" />
    </a>
    <a href="https://github.com/YoruAkio/Mangosu/blob/main/LICENSE">
      <img src="https://img.shields.io/github/license/YoruAkio/Mangosu?color=10b981" alt="License" />
    </a>
  </p>

  <p>
    <a href="#installation">Installation</a> •
    <a href="#key-features">Key Features</a> •
    <a href="#usage">Usage</a> •
    <a href="#configuration">Configuration</a> •
    <a href="#development">Development</a> •
    <a href="docs/configuration.md">Documentation</a> •
    <a href="#acknowledgments--credits">Credits</a>
  </p>

</div>

---

## Installation

### Prebuilt (Linux x86_64)

Download the latest release and install the binary and bundled fonts:

```bash
curl -fsSL \
  https://github.com/YoruAkio/Mangosu/releases/latest/download/mangosu-linux-x86_64.tar.gz \
  | tar -xz

sudo install -Dm755 mangosu-linux-x86_64/mangosu /usr/local/bin/mangosu
sudo mkdir -p /usr/local/share/mangosu
sudo cp -r mangosu-linux-x86_64/assets /usr/local/share/mangosu/
```

Runtime libraries:

```bash
# Arch Linux
sudo pacman -S --needed wayland cairo pango fontconfig

# Debian / Ubuntu
sudo apt install libwayland-client0 libcairo2 libpango-1.0-0 \
  libpangocairo-1.0-0 libfontconfig1
```

### From source

Requirements:

- A compositor with `wlr-layer-shell` support (mango, sway, Hyprland, river, ...)
- Meson, Ninja, `wayland-scanner`, and a C++20 compiler
- `wayland-client`, Cairo, Pango, pangocairo, and fontconfig development headers

```bash
git clone https://github.com/YoruAkio/Mangosu.git
cd Mangosu
meson setup build
meson compile -C build
./build/mangosu
```

On Debian / Ubuntu:

```bash
sudo apt install meson ninja-build pkg-config g++ \
  libwayland-dev libwayland-bin libcairo2-dev libpango1.0-dev \
  libfontconfig1-dev
```

---

## Key Features

- **Native Wayland layer surfaces**:
  - Renders directly through `wlr-layer-shell` with no browser, OBS plugin, or
    Electron runtime.
  - Click-through overlay surfaces that work with normal screen capture.
  - Honors the output scale for HiDPI displays.

- **Live tosu integration**:
  - Reads the tosu v2 WebSocket API (`/websocket/v2`) and reconnects
    automatically.
  - Current beatmap, difficulty, star rating, pp, hits, and song progress.

- **Gameplay-only by default**:
  - Hidden while osu! is in the menu, song select, or results screen.
  - Set `always_show = true` to keep the overlay visible outside gameplay.

- **Focus-aware**:
  - Hides when osu! is not the focused window and returns when you switch back.
  - Set `hide_when_unfocused = false` to keep it visible in the background.

- **Now playing line**:
  - `artist - title [ difficulty ] ( stars★ )` at a configurable position and
    font size.
  - Ellipsized automatically when it does not fit.

- **Stats panel**:
  - White great / ok / meh / miss counters with colored accent bars.
  - Large right-aligned pp with a smaller `pp` suffix.
  - Progress bar under the hit counters only.
  - Optional slider break counter, hidden by default.
  - Hidden counters close up automatically; the panel sizes itself from its
    content, fonts, and padding.

- **Odometer animations**:
  - Digits roll up when a value grows, down when it shrinks, and retarget
    smoothly during fast updates.
  - Fixed reserved slots keep the panel stable while values change.

- **TOML configuration**:
  - Stored in `~/.config/mangosu/mangosu.toml`.
  - Reloaded while running when saved.
  - Panel positions, font sizes, padding, radius, colors, and hit visibility are
    configurable.
  - CLI flags override config values.

---

## Usage

```bash
mangosu
mangosu --version
mangosu -c ~/.config/mangosu/mangosu.toml
```

| Option | Description | Default |
| --- | --- | --- |
| `-c, --config PATH` | configuration file | `~/.config/mangosu/mangosu.toml` |
| `-u, --url URL` | tosu address, `host:port` or a full `ws://` URL | `ws://127.0.0.1:24050/websocket/v2` |
| `-F, --font FAMILY` | now playing font family | `Allo` |
| `-b, --background COLOR` | panel color as `#RRGGBB` or `#RRGGBBAA` | `#0B0C12E6` |
| `-m, --margin PX` | minimum distance from the screen edges | `24` |
| `-p, --position FRAC` | vertical centre of the stats panel, 0 to 1 | `0.87` |
| `-s, --scale FACTOR` | multiplier applied to every font and panel size | `1.0` |
| `-V, --version` | print the current version | |
| `-h, --help` | print usage | |

Examples:

```bash
# slightly higher stats panel
mangosu -p 0.82

# larger overlay for a 1440p recording
mangosu -s 1.2 -m 32

# use a config from somewhere else
mangosu -c ~/overlays/mangosu.toml
```

---

## Configuration

On first run Mangosu creates `~/.config/mangosu/mangosu.toml`, or
`$XDG_CONFIG_HOME/mangosu/mangosu.toml` when `XDG_CONFIG_HOME` is set. The file
is created with the defaults below and reloaded while Mangosu runs.

```toml
url = "ws://127.0.0.1:24050/websocket/v2"
font = "Allo"
background = "#0B0C12E6"
margin = 24
scale = 1.0

# show the overlay outside gameplay (menu, song select, results)
always_show = false

# hide the overlay while another window is focused
hide_when_unfocused = true

[now_playing]
# centre of the title on screen, 0 = left/top edge, 1 = right/bottom edge
x = 0.5
y = 0.06
font_size = 20

[stats]
# centre of the stats panel; values are clamped so the panel stays on screen
x = 1.0
y = 0.87
hit_font_size = 20
pp_font_size = 40
pp_suffix_font_size = 30
padding_x = 12
padding_y = 10
radius = 16

[hits]
# show or hide each counter; hidden counters are removed from the layout
great = true        # 300
ok = true           # 100
meh = true          # 50
miss = true         # 0
slider_break = false
```

`x` and `y` place the centre of each panel at that fraction of the output.
`margin` is the minimum gap kept between a panel and the screen edge. `scale`
multiplies all configured sizes, so it can be used for a quick global resize on
top of the per-font values. The stats panel sizes itself from its content,
fonts, and padding.

`always_show` controls whether the overlay appears outside gameplay. It is
`false` by default, so the panels only show while a beatmap is being played.
Set it to `true` to keep them visible in the menu, song select, and results
screen. The hyphenated `always-show` key is accepted as an alias.

`hide_when_unfocused` hides the overlay while another window is focused and
shows it again when osu! regains focus. It is `true` by default. Set it to
`false` to keep the overlay visible when osu! is in the background. This uses
the compositor's `wlr-foreign-toplevel-management` protocol, which is supported
by compositors such as sway, Hyprland, river, and mango.

An older `mangosu.toml` next to the executable is migrated to the config
directory automatically, so rebuilding or wiping `build/` does not lose the
configuration.

See [docs/configuration.md](docs/configuration.md) for the full reference,
position and size recipes, and troubleshooting.

---

## Development

Built with C++20, Meson, Wayland, Cairo, Pango, and fontconfig.

### Build

```bash
meson setup build
meson compile -C build
```

### Format check

```bash
clang-format --dry-run --Werror src/*.cpp src/*.h src/*/*.cpp src/*/*.h
```

### Versioning and releases

The version lives in `meson.build` and is exposed through:

```bash
mangosu --version
```

Current version: **0.2.2**.

Releases are built by [`.github/workflows/release.yml`](.github/workflows/release.yml).
Pushing a matching tag creates a GitHub release with the Linux x86_64 tarball
and `SHA256SUMS`:

```bash
git tag v0.2.2
git push origin v0.2.2
```

The workflow verifies that the tag matches the Meson project version before
building.

### Source layout

```text
src/
├── main.cpp                  Entry point
├── app.cpp, app.h            Event loop, config reload and panel wiring
├── config.cpp, config.h      TOML config, CLI options and version
├── overlay/                  Layer surface panels and their layout
├── render/                   Cairo/pango painter, theme, fonts, rolling digits
├── tosu/                     WebSocket client and payload parsing
├── util/                     Number formatting
└── wayland/                  Registry, outputs, shm buffers and layer shell
assets/fonts/                 Allo and Poppins fonts
docs/                         Configuration documentation
protocols/                    Vendored layer-shell, toplevel, and xdg-shell XML
vendor/nlohmann/json.hpp      JSON parser used by the tosu client
vendor/toml++/toml.hpp        TOML parser used by the config loader
```

---

## Acknowledgments & Credits

- **[tosu](https://github.com/tosuapp/tosu)**: The osu! memory reader and
  WebSocket API that powers the overlay's live data.
- **[osu!](https://osu.ppy.sh/)**: The game this overlay is built for.
- **[wlroots](https://gitlab.freedesktop.org/wlroots/wlroots)**: The
  `wlr-layer-shell` protocol used for click-through overlay surfaces.
- **[Wayland](https://wayland.freedesktop.org/)**: The display protocol and
  client libraries.
- **[Cairo](https://www.cairographics.org/) / [Pango](https://pango.gnome.org/)**:
  Vector drawing and text layout.
- **[fontconfig](https://www.freedesktop.org/wiki/Software/fontconfig/)**: Font
  discovery and bundled font loading.
- **[toml++](https://github.com/marzer/tomlplusplus)**: TOML parsing.
- **[nlohmann/json](https://github.com/nlohmann/json)**: JSON parsing.
- **[Allo](https://allo.joshpuckett.me)** by Josh Puckett: Now playing font.
- **[Poppins](https://fonts.google.com/specimen/Poppins)**: Stats font.

Mangosu is not affiliated with ppy or the osu! team.

---

## License

MIT. See [LICENSE](LICENSE).
