# Watt

![Watt](screenshot.png)

Battery care and power use for an Omarchy laptop, in the spirit of AlDente:
cap charging at about 80 % so a laptop that lives on the charger keeps its
battery young, see where the power goes, and switch power profiles, all in
one window that follows the Omarchy theme and language.

- **Charge limit**: Protect (~80 %, Lenovo's Long_Life conservation mode),
  Full (100 %), or Fast, through the battery's `charge_types` in sysfs. When
  that file isn't writable for you, polkit asks for your password.
- **Charge and power history** for the last hour, 6 hours, day, or week, from
  UPower, with charging periods marked along the bottom and the limit as a
  dashed line.
- **Energy by app**: Linux has no per-process energy meter, so Watt splits
  the chip's measured power (amdgpu's PPT sensor) by each app's CPU time and
  GPU time (DRM fdinfo). Whatever the battery delivers beyond the chip shows
  as "Display, Wi-Fi & rest". Helper processes count toward the app that
  started them when they run the same binary (browser tabs, Electron).
- **System**: CPU, GPU, memory, chip power, fan, and how full the SSD is,
  with sparklines.
- **Power profile**: power-saver, balanced, or performance via
  power-profiles-daemon.

## Shortcuts

| Key   | Action                                           |
|-------|--------------------------------------------------|
| Space | Switch between the ~80 % limit and a full charge |
| F     | Fast charging                                    |
| P     | Next power profile                               |
| C     | Chart: charge level or power draw                |
| 1 – 4 | Chart period: 1 h, 6 h, 24 h, 7 days             |
| ?     | Show or hide shortcuts                           |
| Q     | Quit                                             |

## Command line

Every command takes `--json`, exits 0 or 1, and prints errors on stderr.

```sh
watt status --json
watt limit protect        # or full, fast
watt profile balanced     # or power-saver, performance
watt skill install        # teaches Claude Code these commands
```

## Build

```sh
bin/build     # build/watt
bin/test      # Qt Test, offscreen
bin/install   # makepkg -fsi, puts Watt in the app launcher
```

Needs `qmake6`, `make`, a C++ compiler, and Qt 6 (base, declarative,
wayland), all part of Omarchy.

## Bar widget

`bar/` is an Omarchy shell plugin (`kushpaffer.watt`): a bolt colored by the
power profile (green for power saver, the bar's own color for balanced, red
for performance), with an accent dot while charging. At 15 % or less, off the
charger, it switches to the theme's urgent color and pulses. A left click
opens a small overview like Omarchy's own popups (charge, draw, time left,
health, and buttons for the charge limit and power profile); a right click
opens Watt, a middle click refreshes. Copy it
to `~/.config/omarchy/plugins/watt` and add it with
`omarchy bar put kushpaffer.watt`.
