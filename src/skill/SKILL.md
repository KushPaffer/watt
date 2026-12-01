---
name: watt
description: Read the laptop battery and change its charge limit or power profile with the watt command. Use when asked about battery level, battery health, the 80 % charge limit, conservation or long-life charging, or power profiles.
---

# watt

`watt` shows and changes the battery charge limit and the power profile.
Every command takes `--json`, exits 0 on success and 1 on failure, and
prints errors on stderr.

- `watt status --json` — percent, status, power draw (W), health, cycles,
  charge mode, the limit it implies, minutes remaining, power profile.
- `watt limit protect` — stop charging at about 80 % (Long_Life). Best for a
  laptop that stays plugged in.
- `watt limit full` — charge to 100 % (Standard), e.g. before a trip.
- `watt limit fast` — charge to 100 % faster (Fast), if the battery offers it.
- `watt profile power-saver|balanced|performance` — switch the power profile.

Changing the limit may show a polkit password prompt on the user's screen.
`watt open` (or just `watt`) opens the window.
