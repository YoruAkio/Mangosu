<div align="center">

<img src="assets/mangosu.png" alt="Mangosu logo" width="180" />

# Mangosu

<strong>Native overlay for <em>osu!</em> on Wayland, X11, and Windows with live tosu stats, pp, and now playing info.</strong>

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
    <a href="#preview">Preview</a> •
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

## Preview

<p align="center">
  <a href="assets/preview/mangosu.png">
    <img src="assets/preview/mangosu.png" alt="Mangosu overlay screenshot" width="48%" />
  </a>
  <a href="https://youtu.be/FL_kbOieqVU">
    <img src="https://img.youtube.com/vi/FL_kbOieqVU/maxresdefault.jpg" alt="Mangosu demo video on YouTube" width="48%" />
  </a>
</p>

<p align="center">
  <sub>Screenshot &nbsp;·&nbsp; <a href="https://youtu.be/FL_kbOieqVU">▶ Watch the demo on YouTube</a> (click the thumbnail)</sub>
</p>

---

## Installation

### Prebuilt (Linux x86_64)

Download a release archive (each archive includes `mangosu`, assets/docs, and a matching `libmangosu_gl.so` for hook mode):

```bash
# 64-bit/WoW64 Wine process (common for osu-winello / yawl-winello) or desktop overlay
curl -fsSL \
  https://github.com/YoruAkio/Mangosu/releases/latest/download/mangosu-linux-x86_64.tar.gz \
  | tar -xz

# 32-bit Wine prefix (WINEARCH=win32)
curl -fsSL \
  https://github.com/YoruAkio/Mangosu/releases/latest/download/mangosu-linux-x86_64-i686.tar.gz \
  | tar -xz

sudo install -Dm755 mangosu-linux-x86_64/mangosu /usr/local/bin/mangosu
sudo mkdir -p /usr/local/share/mangosu
sudo cp -r mangosu-linux-x86_64/assets /usr/local/share/mangosu/
```

### Prebuilt (Windows x86_64)

Download `mangosu-windows-x86_64.zip` from the latest release, extract it, and run `mangosu.exe`.

- The zip includes the required MSYS2/UCRT64 runtime DLLs and bundled assets.
- Keep `mangosu.exe` and the `assets/` folder together (or install assets in a location discoverable by Mangosu).
- Mangosu reads config from `%APPDATA%\mangosu\config.toml` on Windows.
- Use Windowed or Borderless mode for the external overlay. Exclusive fullscreen cannot be overlaid by topmost layered windows.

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

- Wayland backend: a compositor with `wlr-layer-shell` support (mango, sway, Hyprland, river, ...)
- X11 backend: an X11 session/WM (XFCE, Plasma X11, i3, Openbox, ...). A compositor (picom/compositor) is recommended for transparent corners.
- Meson, Ninja, and a C++20 compiler
- Common: Cairo, Pango, pangocairo, fontconfig
- Wayland build deps: `wayland-client`, `wayland-scanner`, wlr-layer-shell protocol support
- X11 build deps: `x11`, `xext`, `xrandr`, `xfixes`, `xrender`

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
  libfontconfig1-dev libx11-dev libxext-dev libxrandr-dev libxfixes-dev libxrender-dev
```

---

## Key Features

- **Native overlay (Wayland + X11 + Windows)**:
  - Wayland: renders through `wlr-layer-shell` with no browser, OBS plugin, or
    Electron runtime.
  - X11: renders transparent always-on-top overlay windows (click-through) for
    XFCE, Plasma X11, i3/Openbox and other X11 sessions.
  - Windows: renders transparent, click-through, topmost layered Win32 windows
    that follow the osu! client area (no injection, no hook DLL required).
  - Optional experimental Windows hook mode (`backend = "win32_hook"`, build with
    `-Dwin32_hook=enabled`) publishes overlay frames to shared memory and a
    matching hook DLL renders them inside the osu! swap chain (D3D11/OpenGL/D3D9).
    Building/selecting the backend alone is not enough: load
    `mangosu_hook_x64.dll`/`mangosu_hook_x86.dll` into the matching osu! process
    with a trusted injector/launcher you control. Unsigned DLL injection can
    trigger AV false positives and carries Bancho/anti-cheat risk.
  - Works with normal screen capture.
  - Honors output scale for HiDPI displays where available.
  - Follows the osu! window across monitors, automatically using the output
    that contains the game.

- **Live tosu integration**:
  - Reads the tosu v2 WebSocket API (`/websocket/v2`) and reconnects
    automatically.
  - Current beatmap, difficulty, star rating, pp, hits, and song progress.

- **Gameplay and results by default**:
  - Visible during gameplay and on the result screen; hidden in the menu and
    song select.
  - Set `always_show` to a list such as `"menu, song_select, playing"` to
    choose which screens show the overlay.

- **Focus-aware**:
  - Hides when osu! is not the focused window and returns when you switch back.
  - Set `hide_when_unfocused = false` to keep it visible in the background.

- **Now playing line**:
  - `artist - title [ difficulty ] ( stars★ )` at a configurable position and
    font size.
  - Ellipsized automatically when it does not fit.

- **Stats panel**:
  - White great / ok / meh / miss counters with colored accent bars.
  - Large right-aligned pp with a smaller `pp` suffix. It starts at 0 during
    gameplay and shows the full-combo maximum in song select when
    `song_select` is included in `always_show`.
  - Progress bar under the hit counters only.
  - Optional slider break counter, hidden by default.
  - Hidden counters close up automatically; the panel sizes itself from its
    content, fonts, and padding.

- **Mods bar**:
  - Fully rounded bar above the stats panel with icons for the active mods.
  - Supports osu!stable mods through the tosu `play.mods` data.
  - The right edge stays on the stats panel while the bar grows left; one mod
    is a circle and more mods form a pill.
  - New icons scale and fade in with a short, smooth animation.

- **Odometer animations**:
  - Digits roll up when a value grows, down when it shrinks, and retarget
    smoothly during fast updates.
  - Page changes roll the counters and pp to their new values.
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
| `-c, --config PATH` | configuration file | Linux: `~/.config/mangosu/mangosu.toml` / Windows: `%APPDATA%\mangosu\config.toml` |
| `-u, --url URL` | tosu address, `host:port` or a full `ws://` URL | `ws://127.0.0.1:24050/websocket/v2` |
| `-F, --font FAMILY` | overlay font family | `Allo` |
| `-b, --background COLOR` | panel color as `#RRGGBB` or `#RRGGBBAA` | `#0B0C12E6` |
| `-B, --backend NAME` | display backend: `auto`, `wayland`, or `x11` | `auto` |
| `-M, --mode MODE` | overlay mode: `window` or `hook` (shared-memory GL hook) | `window` |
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
# display backend: auto, wayland, or x11
backend = "auto"
# overlay mode: window (desktop overlay) or hook (in-game via LD_PRELOAD)
mode = "window"
margin = 24
scale = 1.0

# screens where the overlay is visible: false = gameplay only, true = all
# or a comma-separated list such as "menu, song_select, playing"
always_show = "playing, result"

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

[mods]
# icon size and how the mods bar sits on the stats panel
icon_size = 22
right_inset = 0
overlap = 9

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

The mods bar is a separate surface that follows the stats panel. `icon_size`
sets the icon size, `right_inset` moves it left from the stats panel's right
edge, and `overlap` dips it into the stats panel top. It shows nothing when the
current play has no mods.

`always_show` chooses which screens show the overlay. It defaults to
`"playing, result"`. `false` keeps the original gameplay-only behavior and
`true` shows it on every screen with beatmap data. A string lists exactly the
screens to show:

```toml
# menu, song select, and gameplay
always_show = "menu, song_select, playing"

# or song select, gameplay, and results
# always_show = "song_select, playing, result"
```

The accepted names are `menu`, `song_select`, `result`, `playing`, and `all`.
Names are case-insensitive, spaces and hyphens are treated like underscores, and
a TOML array such as `["song_select", "playing"]` works too. Include `playing`
when the overlay should remain visible during a play. An unknown name makes the
config fail to load with an error. The hyphenated `always-show` key is accepted
as an alias.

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

Built with C++20, Meson, Cairo, Pango, and fontconfig. Display backends: Wayland (`wlr-layer-shell`) and X11 (Xlib/XRandR/XShape/XShm).

### Build

```bash
meson setup build
meson compile -C build

# backend-specific builds
meson setup build-x11-only -Dwayland=disabled -Dx11=enabled
meson setup build-wayland-only -Dwayland=enabled -Dx11=disabled

# 32-bit GL hook for osu!stable (Wine)
meson setup build-hook32 --cross-file cross/i686-linux-gnu.txt -Ddaemon=false -Dgl_hook=true -Dwayland=disabled -Dx11=disabled
meson compile -C build-hook32
```

### In-game hook mode (experimental)

Run the daemon in hook mode, then launch the game with `LD_PRELOAD` pointing to the `libmangosu_gl.so` from the release archive that matches the game/Wine process architecture.

```bash
# terminal 1 (tosu running)
./mangosu --mode hook

# terminal 2 (osu!stable on Wine / osu-winello)
env LD_PRELOAD="$PWD/libmangosu_gl.so" osu-wine
```

Use `mangosu-linux-x86_64.tar.gz` for 64-bit/WoW64 Wine setups (common with osu-winello/yawl-winello). Use `mangosu-linux-x86_64-i686.tar.gz` for a 32-bit Wine prefix.

The daemon renders panels and publishes them to POSIX shared memory (`/mangosu_overlay`).
The hook intercepts `glXSwapBuffers` / `eglSwapBuffers` and draws the overlay inside the game frame.
If preload fails with `wrong ELF class: ELFCLASS32/64`, use the other archive.
Set `MANGOSU_HOOK_TEST=1` to draw a small test square to confirm the hook is loaded.

### Format check

```bash
clang-format --dry-run --Werror src/*.cpp src/*.h src/*/*.cpp src/*/*.h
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
- **[Allo](https://allo.joshpuckett.me)** by Josh Puckett: Overlay font.
- **[osu!resources](https://github.com/peppy/osu-resources)**: Mod icons,
  licensed under CC BY-NC 4.0.

Mangosu is not affiliated with ppy or the osu! team.

---

## License

The Mangosu source is MIT; see [LICENSE](LICENSE). Bundled mod icons come from
osu!resources under CC BY-NC 4.0; see
[assets/mods/README.md](assets/mods/README.md).
