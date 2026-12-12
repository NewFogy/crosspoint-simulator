# M5Stack PaperDIY profile

`-DSIMULATOR_DEVICE_PAPERDIY` selects the PaperDIY K159 profile. Use the
`simulator_paperdiy` environment from the sample PlatformIO file for your OS.

## What it models

| | |
|---|---|
| Board name | `m5stack_paperdiy` |
| Panel | 960x540 landscape, one bit per pixel in the framebuffer (`ED047TC1` in the window title) |
| Controller reported | `DisplayController::LgfxEpd` |
| Input | Up, Down, Back, Confirm and Power. There is no Left or Right key. |
| Touch | none, mouse input is ignored |
| Clock | no RTC: `HalClock::isAvailable()` is false until the firmware sets the time |
| Frontlight, tilt, haptics | none |
| Cold boot | counts as a power-button boot, like the firmware |

On the device the two side keys give Up and Down when tapped, Back and Confirm
when held, and Power when held together. The simulator exposes those logical
buttons directly. The physical key to button mapping is covered by the SDK's host
tests, not here.

## What it does not model

E-paper refresh timing, waveforms and ghosting. The PM1 power chip, battery and
charging. Panel orientation. The simulator draws the framebuffer the firmware
produced, so layout, text, fonts, menus and page content are what you see, but
how the panel physically renders them needs the device.

## Checks

```sh
python3 tests/check-profile-selection.py   # profile contract and invalid combinations
sh tests/run-paperdiy.sh                   # geometry, capabilities, keys, clock, touch
```

For screenshots of the full UI use `CROSSPOINT_SIM_INPUT_SCRIPT` and
`CROSSPOINT_SIM_SCREENSHOTS` from the consuming firmware project (see the README).
