# Classic line (1.2.x): the original skin and engine, now with a Gen2 build

The SDK port (Akai's MPC Plugin SDK, 1.1.0) lives on the branch `sdk-port`; it was never published. This line keeps the original
open-mpc wrapper build, the original look and adds an aarch64 build for Gen2 (`targets` in `vst/vst.json`).

- Source: tag `vibe-fx-vst-v1.0.0` plus the Gen2 target, version 1.2, a release workflow and screenshots.
- Wrapper: `nachtaktiv303/mpc-vst-plugins`, branch `classic-wrapper-fix` = open-mpc `10ffa294` plus one commit that reports the value a
  Q-Link nudge settled on back to the host (option and whole-number params). Without it MPC's Q-Link display lags one step behind.
  Pin = `62f08a4021f271b4cf97ae1ad31bdf2ce44a0f04` (in `.github/workflows/release.yml`); push the branch before running the workflow.
- Delay sync and division are touch-only: the popup does not work on Q-Links (see `vst/layout.conf`).
- Checked on an MPC Live III (Gen2, MPC OS 3.10.1) with a local aarch64 build (zig, no Docker). Gen2 plugins are installed as a folder
  in `<drive>/VST2 Plugins/` (`plugin.json` + `.so` + `Plugin Skins/`); stop the MPC program before replacing a loaded `.so`
  (overwriting it in place crashes MPC with SIGBUS).
- Screenshots: `screenshots/`, taken from the device with a drmgrab build for aarch64.
