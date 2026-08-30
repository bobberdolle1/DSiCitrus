# DSiCitrus

**DSiCitrus** is an open-source Nintendo DSi homebrew utility designed to help reduce LCD yellowing by displaying a sustained, uniform white image across the displays for extended periods. It also includes an interactive LCD diagnostic mode to evaluate screen health.

Inspired by [GreenCitrus](https://github.com/Vyacguru/GreenCitrus) for Nintendo 3DS.

---

## Features

- **True Uniform Full-Spectrum White**: Direct 15-bit hardware RGB output ($R=31, G=31, B=31$ / `#FFFFFF`) with zero on-screen text, borders, or artifacts during treatment.
- **Selective Screen Treatment**:
  - `A`: Both screens
  - `X`: Top screen only (bottom screen remains black)
  - `B`: Bottom screen only (top screen remains black)
- **Timer Presets**: 6 hours, 12 hours, 24 hours (default), 48 hours, and Unlimited.
- **Temporary Status Overlay**: Press `SELECT` during treatment to view a 5-second status HUD (elapsed time, remaining time, battery level) without interrupting the session.
- **Safe Power & Session Management**:
  - Built with the classic, battle-tested `libnds` runtime for maximum loader compatibility.
  - Native sleep mode when the DSi hinge is closed.
  - Safe transition to black screens upon timer completion (leaves console on safely).
  - Clean cancel mechanism (hold `START` for 2 seconds) and emergency reset (`L+R+START+SELECT`).
  - Read-only execution: zero filesystem writes during operation.
- **LCD Diagnostics Mode (`Y`)**: 7 test patterns (White, Black, Red, Green, Blue, 50% Gray, and smooth RGB Color Cycle) to check for yellowing, stuck pixels, clouding, backlight bleed, and top/bottom color uniformity.

---

## Installation

1. Download the latest `DSiCitrus.nds` from the [Releases](https://github.com/bobberdolle1/DSiCitrus/releases) page.
2. Copy `DSiCitrus.nds` to your SD card (recommended: `SD:/roms/homebrew/DSiCitrus.nds`).
3. Launch via **TWiLight Menu++** or **Unlaunch**.

---

## Usage

### Main Menu
- **`A`**: Start treatment on **both screens** (`#FFFFFF`)
- **`SELECT`**: Open **LCD Diagnostics** mode
- **`D-Pad UP / DOWN`**: Change timer preset (6h / 12h / 24h / 48h / Unlimited)
- **`START`**: Exit cleanly to loader

### Treatment Mode
- After starting, a 5-second countdown is displayed, then all UI elements disappear.
- **`SELECT`**: Show temporary status overlay for 5 seconds.
- **`Hold START (2s)`**: Cancel treatment and return to Main Menu.
- **`L + R + START + SELECT`**: Emergency soft reset.

### Diagnostics Mode
- **`D-Pad LEFT / RIGHT`**: Switch color test pattern.
- **`A`**: Toggle automatic RGB color cycle.
- **`D-Pad UP / DOWN`**: Adjust cycle speed (1x, 2x, 4x, 8x).
- **`SELECT`**: Toggle on-screen display (OSD) text on/off.
- **`START`**: Return to Main Menu.

> **Note:** Individual top/bottom screen treatment was removed in v1.2.0: the
> `X`/`Y` buttons are not forwarded to homebrew by nds-bootstrap when launched
> in DSi mode (see [issue #1](https://github.com/bobberdolle1/DSiCitrus/issues/1)).
> Treating both screens simultaneously is the recommended usage anyway.

---

## LCD Yellowing Disclaimer

> **Important:** Results vary depending on the panel type, manufacturing batch, and the cause/severity of the LCD yellowing. This software does not physically repair damaged polarizers or degraded adhesives and cannot guarantee reversal in all cases.

- **Brightness:** Set your DSi screen brightness to **MAX** in System Settings before starting treatment.
- **Power:** Keep your DSi connected to official AC power during treatment sessions.
- **Ventilation:** Keep the console open in a well-ventilated area.
- **Discretion:** Prolonged LCD operation is performed at the user's discretion.

---

## Building from Source

### Prerequisites
- [devkitPro](https://devkitpro.org/) with `devkitARM`.
- Classic `libnds` **1.8.3** runtime installed as `$(DEVKITPRO)/libnds18`
  (headers + `libnds9.a`), and the classic default ARM7 binary as
  `$(DEVKITPRO)/libnds/default.elf` (from the `default-arm7` package, v0.7.4).
- `ndstool` (included in devkitPro tools).

### Compilation
```bash
# Set environment variables if not already set:
export DEVKITPRO=/opt/devkitpro
export DEVKITARM=/opt/devkitpro/devkitARM

# Build DSiCitrus.nds:
make
```

Alternatively, build using the Python helper:
```bash
python build.py
```

Output: `DSiCitrus.nds`

---

## Credits & References

- [GreenCitrus](https://github.com/Vyacguru/GreenCitrus) by Vyacguru — Original concept and inspiration for 3DS.
- [devkitPro](https://devkitpro.org/) & [calico](https://github.com/devkitPro/calico) — Modern Nintendo DS/DSi homebrew toolchain and runtime.
- [DS LCD Tester](https://www.gamebrew.org/wiki/DS_LCD_Tester) — Reference for LCD diagnostics patterns.

---

## License

This project is licensed under the [MIT License](LICENSE).
