# Mangosu configuration

Mangosu reads a TOML configuration file, watches it for changes, and applies
valid edits while it is running. This page is the reference for every option.

## Location

Linux:

```text
~/.config/mangosu/mangosu.toml
```

Windows:

```text
%APPDATA%\mangosu\config.toml
```

If `XDG_CONFIG_HOME` is set on Linux, the file is created at
`$XDG_CONFIG_HOME/mangosu/mangosu.toml` instead. Use `-c PATH` to load a custom
file:

```bash
mangosu -c ~/overlays/mangosu.toml
```

A missing file is created with the defaults. An older `mangosu.toml` next to
the executable is migrated to the config directory automatically.

## Precedence

Values are applied in this order, from highest to lowest:

1. Command line options (`-u`, `-m`, `-p`, `-s`, ...)
2. The TOML file
3. Built-in defaults

This means `-p 0.72` keeps overriding `[stats] y` even after you edit the file
or reload it.

## Live reload

The file's modification time and size are checked every 250 ms. Saving a valid
change updates the panels without restarting Mangosu. Invalid TOML is reported
on stderr and the last valid configuration stays active.

## Default configuration

```toml
url = "ws://127.0.0.1:24050/websocket/v2"
font = "Allo"
background = "#0B0C12E6"
# display backend: auto, wayland, x11, win32, or win32_hook
backend = "auto"
# overlay mode: window (desktop overlay) or hook (linux gl shared-memory publisher)
mode = "window"
margin = 24
scale = 1.0

# screens where the overlay is visible: false = gameplay only, true = all
# or a comma-separated list such as "menu, song_select, playing"
always_show = "playing, result"

# hide the overlay while another window is focused
hide_when_unfocused = true

[now_playing]
x = 0.5
y = 0.06
font_size = 20

[stats]
x = 1.0
y = 0.87
hit_font_size = 20
pp_font_size = 40
pp_suffix_font_size = 30
padding_x = 12
padding_y = 10
radius = 16

[mods]
icon_size = 22
right_inset = 0
overlap = 9

[hits]
great = true
ok = true
meh = true
miss = true
slider_break = false
```

## Top-level options

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `url` | string | `ws://127.0.0.1:24050/websocket/v2` | tosu WebSocket address. A full `ws://` URL is expected in the file. |
| `font` | string | `Allo` | Font family for all overlay text. |
| `background` | string | `#0B0C12E6` | Stats panel color as `#RRGGBB` or `#RRGGBBAA`. |
| `backend` | string | `"auto"` | Display backend: `auto`, `wayland`, `x11`, `win32`, or `win32_hook`. |
| `mode` | string | `"window"` | Overlay mode: `window` (desktop overlay windows) or `hook` (publish frames to shared memory for `libmangosu_gl.so`; Linux GL hook). |
| `margin` | integer | `24` | Minimum distance in pixels between a panel and the screen edge. |
| `scale` | number | `1.0` | Multiplier applied to every font and panel size. |
| `always_show` | boolean, string, or array | `"playing, result"` | Screens where the overlay is visible. `false` = gameplay only, `true` = all. |
| `hide_when_unfocused` | boolean | `true` | Hide the overlay while another window is focused. |

All overlay text uses the `font` family. Mangosu bundles Allo, so the default
works without installing anything system-wide.

## Visibility

Mangosu reads the game state from tosu and shows the panels during gameplay and
on the result screen by default. The menu, song select, and editor are hidden.
This keeps the overlay off the menu and song select.

`always_show` selects which screens show the overlay. It defaults to
`"playing, result"`.

- `false` shows gameplay only.
- `true` shows the overlay on every screen with beatmap data.
- A comma-separated string lists exactly the screens to show.

```toml
# menu, song select, and gameplay
always_show = "menu, song_select, playing"

# or song select, gameplay, and results
# always_show = "song_select, playing, result"
```

The accepted names are `menu`, `song_select`, `result`, `playing`, and `all`.
Names are case-insensitive, spaces and hyphens are treated like underscores, and
a TOML array such as `["song_select", "playing"]` works too. Include `playing`
when the overlay should stay visible during a play. An unknown name makes the
config fail to load with an error. `always-show` is accepted as an alias for the
key.

The overlay still needs beatmap data, so it stays hidden while tosu is
disconnected or no beatmap is loaded.

`hide_when_unfocused = true` hides the overlay when osu! loses focus, for
example while you browse YouTube or Spotify, and shows it again when you switch
back to osu!. Set it to `false` to keep the overlay visible in the background.
`hide-when-unfocused` is accepted as an alias. This option uses the compositor's
`wlr-foreign-toplevel-management` protocol; if the compositor does not provide
it, the overlay stays visible because focus cannot be determined.

## Multi-monitor

Mangosu follows the osu! window automatically. Panel positions stay relative to
the monitor/output that contains the game, and no per-monitor configuration is
needed.

- **Wayland:** uses `wlr-foreign-toplevel-management` output reports. If the
  compositor does not report toplevel outputs, panels fall back to the
  compositor default output.
- **X11:** uses EWMH window properties (`_NET_ACTIVE_WINDOW`, window
  class/title) and RandR monitor geometry. If monitor/state hints are missing,
  Mangosu falls back to the default screen and keeps the overlay visible.

## Backend selection

`backend = "auto"` (default) prefers Wayland when `WAYLAND_DISPLAY` is set, then
falls back to X11 when `DISPLAY` is set. On Windows it selects the Win32 backend.
Use `--backend wayland`, `--backend x11`, or `--backend win32` to force a backend.

X11 notes:
- transparent corners require a compositor (picom/compton or desktop compositor)
- click-through/focus behavior depends on WM EWMH support
- fullscreen games may cover the overlay on some WMs; borderless/windowed is the
  most reliable mode

Windows notes:
- the external overlay uses transparent layered Win32 windows (`WS_EX_LAYERED` + `UpdateLayeredWindow`)
- windows are click-through (`WS_EX_TRANSPARENT`) and do not steal focus (`WS_EX_NOACTIVATE`)
- panels track osu!lazer/osu!stable client bounds in Windowed/Borderless mode
- true Exclusive Fullscreen cannot be overlaid by topmost external windows
- experimental `win32_hook` backend publishes overlay frames to `Local\\mangosu_overlay` shared memory for the hook DLL. Building with `-Dwin32_hook=enabled` and selecting `backend = "win32_hook"` starts only that publisher; the overlay is drawn only after the matching hook DLL is loaded into the osu! process (`mangosu_hook_x64.dll` for x64 osu!, `mangosu_hook_x86.dll` for x86). Load/inject the DLL with a trusted injector or launcher you control, then start Mangosu with `backend = "win32_hook"`. Unsigned DLLs may trigger AV false positives, and injection carries Bancho/anti-cheat risk.

## `[now_playing]`

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `x` | number | `0.5` | Horizontal centre of the title, 0 = left edge, 1 = right edge. |
| `y` | number | `0.06` | Vertical centre of the title, 0 = top edge, 1 = bottom edge. |
| `font_size` | number | `20` | Title font size before `scale` is applied. |

`x` and `y` are normalized screen coordinates for the centre of the text. The
panel is clamped by `margin`, so it cannot leave the screen. Long titles are
ellipsized to the space available around the requested position.

## `[stats]`

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `x` | number | `1.0` | Horizontal centre of the stats panel. |
| `y` | number | `0.87` | Vertical centre of the stats panel. |
| `hit_font_size` | number | `20` | Great/ok/meh/miss/slider-break counter size. |
| `pp_font_size` | number | `40` | pp number size. |
| `pp_suffix_font_size` | number | `30` | `pp` suffix size. |
| `padding_x` | number | `12` | Horizontal space inside the panel. |
| `padding_y` | number | `10` | Vertical space inside the panel. |
| `radius` | number | `16` | Panel corner radius. |

The stats panel auto-sizes from its content. Changing fonts or padding changes
the panel dimensions. Hit column widths, accent bars, progress bar, and gaps
follow `hit_font_size` so the layout keeps its proportions.

The pp value is right-aligned, and hidden hit counters are removed from the
layout; the remaining columns close up automatically. During gameplay it shows
the current play's pp, starting at 0 before the first hit. When `always_show`
includes `song_select`, song select shows the maximum pp for a 100% full combo
instead.

## `[mods]`

The mods bar is a separate layered surface that sits on top of the stats panel
and follows it when the stats panel moves or resizes.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `icon_size` | number | `22` | Mod icon size in pixels before `scale`. |
| `right_inset` | number | `0` | Distance from the stats panel's right edge; larger moves the bar left. |
| `overlap` | number | `9` | How far the bar dips into the stats panel's top edge. Use a negative value for a gap. |

The bar is fully rounded and sizes itself from the visible mods. A single mod is
a circle; two or more form a pill. The right edge stays anchored to the stats
panel, so the bar grows to the left as mods are added. New icons scale and fade
in.

Mods come from the tosu `play.mods` object. osu!stable mod bitmasks and mod
names are mapped to the icon assets in `assets/mods/`. Nightcore hides double
time, perfect hides sudden death, and unknown mods fall back to their acronym.
With no mods the bar is hidden.

## `[hits]`

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `great` | boolean | `true` | Show the 300 counter. |
| `ok` | boolean | `true` | Show the 100 counter. |
| `meh` | boolean | `true` | Show the 50 counter. |
| `miss` | boolean | `true` | Show the 0 counter. |
| `slider_break` | boolean | `false` | Show the slider break counter. |

At least one visible counter is recommended; if all five are hidden the stats
panel shows only pp.

## Position examples

Top centre title and bottom-right stats, the original layout:

```toml
[now_playing]
x = 0.5
y = 0.0

[stats]
x = 1.0
y = 0.75
```

Move the title under osu's retries counter and the stats panel higher:

```toml
[now_playing]
x = 0.0
y = 0.12

[stats]
x = 1.0
y = 0.82
```

Place both panels in the middle of the screen:

```toml
[now_playing]
x = 0.5
y = 0.45

[stats]
x = 0.5
y = 0.6
```

## Size examples

Make everything 20% larger:

```toml
scale = 1.2
```

Keep the same panel scale but enlarge only the hit counters:

```toml
[stats]
hit_font_size = 26
```

Add breathing room without changing text size:

```toml
[stats]
padding_x = 20
padding_y = 14
radius = 20
```

## Color examples

Opaque dark panel:

```toml
background = "#0B0C12"
```

Fully opaque blue panel:

```toml
background = "#336699FF"
```

## Troubleshooting

- **My edit does nothing.** Check whether a command line flag is overriding it;
  for example `-p` overrides `[stats] y`.
- **The file is not reloading.** Make sure it is valid TOML. Parse errors are
  printed with a line and column number.
- **The config disappeared.** Mangosu stores it in the user config directory,
  not in `build/`. Rebuilds no longer remove it.
- **Fonts look different.** If the bundled fonts cannot be loaded, Mangosu falls
  back to system fonts. Run it from the source tree or keep `assets/fonts`
  beside the executable.
- **The title is clipped.** Move it away from the screen edge or lower
  `font_size`; long text is ellipsized to the available width.
