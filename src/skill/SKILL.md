---
name: watt
description: Read the laptop battery and change its charge limit or power profile with the watt command. Use when asked about battery level, battery health, the 80 % charge limit, conservation or long-life charging, or power profiles.
---

# watt

`watt` shows and changes the battery charge limit and the power profile.
Every command takes `--json`, exits 0 on success and 1 on failure, and
prints errors on stderr.

- `watt status --json` — percent, status, power draw (W), health, cycles,
  the limit in percent (`limitPercent`), how this laptop limits charging
  (`limitMethod`: `threshold` for any percentage, `modes` for charge_types
  such as Long_Life, `switch` for a conservation mode, empty when it can't),
  minutes remaining, power profile.
- `watt limit protect` — stop charging at about 80 %, on any laptop that can.
  Best for a laptop that stays plugged in.
- `watt limit full` — charge to 100 %, e.g. before a trip.
- `watt limit 70` — any percentage from 50 to 100, when `limitMethod` is
  `threshold` (ThinkPad, ASUS, Framework, Dell, …). Some firmware only takes
  certain values and says so.
- `watt limit fast`, `watt limit Adaptive`, … — a charge mode the battery
  lists in `chargeModes`.
- `watt profile power-saver|balanced|performance` — switch the power profile.

Changing the limit needs no password once Watt's package is installed (its udev
rule hands the controls to the wheel group); otherwise polkit asks on screen.
The limit survives a reboot.
`watt open` (or just `watt`) opens the window.
