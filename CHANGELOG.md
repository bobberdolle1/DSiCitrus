# Changelog

All notable changes to this project will be documented in this file.

## [v1.2.0] - 2026-08-29

### Changed
- **Treatment always targets both screens.** Individual top-screen / bottom-screen
  options removed: the `X`/`Y` buttons are not forwarded to homebrew by
  nds-bootstrap when the app is launched in DSi mode from TWiLight Menu++
  (confirmed with an on-screen `keysCurrent()` debug build; see issue #1).
  Treating both screens at once is the primary use case anyway.
- **Diagnostics mode moved from `Y` to `SELECT`** in the main menu for the same
  reason. The in-diagnostics `SELECT` OSD toggle is unaffected.

### Compatibility note
- Workaround for keeping the removed features: in TWiLight Menu++ open
  Per-Game Settings for DSiCitrus (`Y` on the ROM) and set **Run in DSi Mode**
  to off, then `X`/`Y` work again. See issue #1 for details.

## [v1.1.1] - 2026-08-29

### Fixed
- **Critical:** Black screen freeze on real hardware. `getBatteryLevel()` from
  classic libnds sends a FIFO request to the ARM7 and spins forever waiting for
  a reply. Under nds-bootstrap / TWiLight Menu++ the ARM7 does not answer this
  request, hanging the app before the first frame is drawn (black screen,
  unresponsive buttons; worked in melonDS because its emulated ARM7 replies).
  The battery readout has been removed entirely — the app no longer performs
  any blocking FIFO requests.

## [v1.1.0] - 2026-08-28

### Fixed
- **Critical:** Application froze on a white screen on real hardware and in melonDS.
  The Calico-based ARM9 runtime hung before video initialization under standard
  homebrew loaders. The project has been ported to the battle-tested classic
  libnds runtime (libnds 1.8.3 + default ARM7), which is the combination used by
  the vast majority of homebrew compatible with Unlaunch / TWiLight Menu++.
- Main loop now uses the classic `swiWaitForVBlank()` pattern instead of
  Calico's `pmMainLoop()` / `threadWaitForVBlank()`.

### Changed
- Battery status is now read via classic `getBatteryLevel()` (0-15).
  Note: the AC/charging state is not exposed by the classic libnds API, so it is
  no longer displayed (was shown by the Calico build).
- Both backlights are explicitly powered on via the documented
  `powerOn(PM_BACKLIGHT_TOP | PM_BACKLIGHT_BOTTOM)` API.
- D-Pad navigation in menus uses key repeat (`keysSetRepeat`) for comfort.

## [v1.0.0] - 2026-08-28

### Added
- Initial public release of DSiCitrus for Nintendo DSi.
- Full-screen uniform RGB white (`#FFFFFF`) treatment mode for LCD de-yellowing.
- Screen target selection: Both Screens (`A`), Top Screen only (`X`), Bottom Screen only (`B`).
- Configurable timer presets: 6h, 12h, 24h (default), 48h, and Unlimited.
- Non-intrusive 5-second status overlay (`SELECT`) displaying elapsed time, remaining time, power/battery state.
- Safety controls: Hold `START` for 2 seconds to cancel treatment; Emergency combo (`L+R+START+SELECT`).
- Safe transition to black screens upon timer completion without abrupt power cuts.
- LCD Diagnostics mode (`Y`) with 7 test patterns: Pure White, Pure Black, Pure Red, Pure Green, Pure Blue, 50% Gray, and smooth 192-phase RGB color cycle with adjustable speed.
- Modern devkitPro / libnds v2 / Calico integration with safe `pmMainLoop()` power management and lid sleep support.
- Embedded 32x32 custom citrus icon and metadata for TWiLight Menu++ and Unlaunch.
