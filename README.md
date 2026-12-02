# Watt

![Watt](screenshot.png)

Battery care and power use for an Omarchy laptop, in the spirit of AlDente:
cap charging so a laptop that lives on the charger keeps its battery young,
see where the power goes, and switch power profiles, all in one window that
follows the Omarchy theme and language.

- **Charge limit**, through whatever your laptop offers Linux:

  | Laptop | Control in sysfs | In Watt |
  |---|---|---|
  | ThinkPad, ASUS, Framework, Huawei, LG, MSI, Samsung Galaxy Book, System76, Toshiba | `charge_control_end_threshold` (+ start) | a slider, 50–100 % |
  | Dell | thresholds + `charge_types` | the slider plus Adaptive, Standard, Fast |
  | Lenovo IdeaPad, Yoga, Legion (newer kernels) | `charge_types` | Protect (~80 %), Full, Fast |
  | older Lenovo IdeaPad, Samsung | `conservation_mode`, `battery_life_extender` | Protect on or off |

  With a start threshold, charging resumes 5 points below the limit. Some
  firmware only takes a few values (Toshiba and LG only 80 and 100);
  Watt reads back what the laptop kept and says so. If none of these exists,
  Watt says that the laptop can't limit charging.

  The package's udev rule hands these files to the `wheel` group, so no
  password is needed, and applies the saved limit again at every boot, since
  many laptops forget it (`/var/lib/watt/charge-limit`,
  `watt-restore.service`). The restore reads only a regular file, at most
  4 KiB of it without blocking, and gives up after 60 seconds, so a broken
  state file can't hold up the boot or an upgrade. Without the package, polkit asks for your
  password and the limit lasts until the next restart.
- **Charge and power history** for the last hour, 6 hours, day, or week, from
  UPower, with charging periods marked along the bottom and the limit as a
  dashed line.
- **Energy by app**: Linux has no per-process energy meter, so Watt splits
  the chip's measured power (amdgpu's PPT sensor on AMD) by each app's CPU
  time and GPU time (DRM fdinfo). Whatever the battery delivers beyond the
  chip shows as "Display, Wi-Fi & rest". Where the chip's power can't be read
  (Intel keeps RAPL root-only), the battery's draw is split instead, so the
  list fills while on battery. Helper processes count toward the app that
  started them when they run the same binary (browser tabs, Electron).
- **Battery health**, as AlDente shows it: what the battery holds when full
  today against what it held new (`energy_full` / `energy_full_design`),
  with the charge cycles. Above 100 % is normal for a young battery.
- **System**: CPU, GPU, memory, chip power, fan, and how full the SSD is,
  with sparklines.
- **Power profile**: power-saver, balanced, or performance via
  power-profiles-daemon. On Omarchy, Watt switches through
  `omarchy-powerprofiles-set` and saves the choice for both battery and
  charger, so the profile you picked last stays after a reboot and when you
  plug in or unplug, instead of Omarchy's per-source default coming back.

## Install

```sh
git clone https://github.com/KushPaffer/watt && watt/bin/install
```

This builds the package and installs it with pacman (it asks for your sudo
password), so Watt shows up in the app launcher (`Super + Space`). The icon
for the Omarchy bar is a separate plugin,
[omarchy-watt](https://github.com/KushPaffer/omarchy-watt).

To remove Watt and the charge limit it saved:

```sh
sudo pacman -R watt && sudo rm -r /var/lib/watt
```

The laptop keeps the last limit until the next restart; set `watt limit full`
first to charge fully again right away.

## Shortcuts

| Key   | Action                                                  |
|-------|---------------------------------------------------------|
| Space | Switch between protecting the battery and a full charge |
| + / - | Raise or lower the charge limit (slider laptops)        |
| F     | Fast charging                                           |
| P     | Next power profile                                      |
| C     | Chart: charge level or power draw                       |
| 1 – 4 | Chart period: 1 h, 6 h, 24 h, 7 days                    |
| ?     | Show or hide shortcuts                                  |
| Q     | Quit                                                    |

## Command line

Every command takes `--json`, exits 0 or 1, and prints errors on stderr.

```sh
watt status --json
watt limit protect        # ~80 % on any laptop that can; or full
watt limit 70             # any percentage, where the laptop allows it
watt limit fast           # or another charge mode the battery lists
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

To try the window against another laptop's controls, point it at a folder
laid out like `/sys/class/power_supply`:
`WATT_POWER_SUPPLY=/tmp/fake-thinkpad build/watt`.

## Bar widget

`bar/` is the Omarchy bar icon, published as
[omarchy-watt](https://github.com/KushPaffer/omarchy-watt): a bolt colored by
the power profile, with a dot while charging, that opens an overview with the
charge limit and power profile on click and Watt on right-click.
