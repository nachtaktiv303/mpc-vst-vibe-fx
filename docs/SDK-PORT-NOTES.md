# Port of the three nachtaktiv303 MPC plugins to Akai's MPC Plugin SDK

Working notes, written 2026-12-05 so the work can continue on any computer. They cover all three plugins:
[Vibe FX](https://github.com/nachtaktiv303/mpc-vst-vibe-fx), [Dub Station](https://github.com/nachtaktiv303/mpc-vst-dub-station)
and [Mutable Vibe](https://github.com/nachtaktiv303/mpc-vst-mutable-vibe).

## Update 2026-12-11 (replaces older statements below where they differ)
- Tested by the author on a Live III (Gen2). Gen1 (arm32) builds are untested.
- Each repo has hand-styled skins: `skin.json` + `tools/mpcskin.py` generate `skins/`, which is committed and copied verbatim
  by the SDK build. After changing `ui.json`, `skin.json` or parameters: `build.py .`, then
  `python3 tools/mpcskin.py --sdk vendor/mpc-plugin-builder-sdk --params build/params.json --ui ui.json --skin skin.json --out skins`
  (needs Pillow; fonts are taken from macOS), then `build.py .` again.
- The MPC did not show free text labels (headings, brand), so they are part of the background pictures.
- All delays use one Division choice whose first entry is "Free" (no Sync switch). Parameter lists changed for this.
- Mutable Vibe: drive and chorus now sit before reverb and delay; Polyphony shows for Rings models only, LPG Decay for
  Plaits only.
- Dub Station: Panic drops back after 0.4 s; "Saturation" is now "Dly Sat".

## Why
Akai opened the platform with MPC OS 3.10.1 and the [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk)
(MIT). The plugins were community ports (Open MPC wrapper) that only had a 32-bit ARM build, so they ran on Gen1 only. The goal:
one clean SDK build per plugin that runs on Gen1 and Gen2 (`arm32` + `arm64`), listed in the Open MPC catalog.

## Decisions (user, 2026-12-05)
- Port straight to the SDK, no intermediate "convert the old zip" step.
- All three plugins get version **1.1.0**.
- Creator everywhere: **nachtaktiv303** (Dub Station used to say "Lukas" by mistake).
- Each plugin gets a 270x110 browser image at `assets/browser_images/soundsmode.png`.
- Order: Vibe FX, Dub Station, Mutable Vibe. Device tests happen later on an MPC Live III (Gen2), not on the porting day.
- Do not push until the user says so; collect everything first.

## State at the end of 2026-12-05
| Plugin | Port | Simulator test | Device test |
|---|---|---|---|
| Vibe FX | done, 15 params, 3 pages | 20/20 pass | not yet |
| Dub Station | done, 34 params, 5 pages | 20/20 pass | not yet |
| Mutable Vibe | done, 86 params, 6 pages | 19/19 pass + a 20-model sound test | not yet |

Everything is committed locally on `main` of each repo and **not pushed**. A local branch `nachtaktiv303-sdk-1.1` in a clone of
`open-mpc/mpc-vst-plugins` holds the catalog entry updates (no PR yet). The release workflows exist in each repo
(`.github/workflows/release.yml`, `dry_run` defaults to true) but have never run.

## Repo layout (identical in all three)
`plugin.json`, `ui.json`, `src/`, `assets/`, `vendor/mpc-plugin-builder-sdk` (git submodule), `.github/workflows/release.yml`.
Build: `git clone --recursive <repo>; python3 vendor/mpc-plugin-builder-sdk/tools/build.py .`
(downloads Zig once; writes `build/nachtaktiv303 - VST - <Name>/` with both `.so`, skins, `plugin.json`).
Simulator only: `vendor/mpc-plugin-builder-sdk/.sdk-tools/host_sim build/native/<slug>.dylib test [--notes 60,64]`
(the extension is `.so` on Linux).

## Things the SDK taught us (keep these in mind)
- The SDK build only compiles `src/*.cpp` directly in `src/`. C cores are `#include`d into one `.cpp` (add `(Type *)` casts on
  `calloc`; use typed pointers or `decltype`). Mutable Vibe has 45 one-line `src/mi_*.cpp` stubs, one per vendored `.cc`, because
  a single unity build collides on names.
- Parameter order and ids are frozen once released: append new parameters at the end only. The MPC nudges parameter 0 on every
  prepare, so it must be harmless (Mutable Vibe starts with a macro knob, never with the model or a trigger).
- The native menu overlay opens empty on MPC OS 3.10.1.12 (confirmed by Open MPC). Use `"overlay": "knob"` for choice lists.
  `visibleWhen` works (it uses `IndexedEnabling`); `NonZero` does not.
- A choice whose labels are consecutive integers ("1", "2", "3") is classified as `int` by the simulator and the UI generator
  refuses a switch for it. Give such choices real words ("1 Voice", ...).
- Names are static. The old dynamic per-engine macro labels of Mutable Vibe cannot be done, so the four knobs carry both names
  ("Structure/Harm", "Bright/Timbre", "Damping/Morph", "Position/Color").
- Effects get no MIDI. Plugins cannot send MIDI. Sample rate is fixed at 44.1 kHz. Block size varies (32 to 512).
- The MPC Sample loads effects only, as Knob FX with 3 + 3 parameters (`knobs` / `shiftKnobs` in `plugin.json`, 0-based indices).
- Six function keys per screen: keep to six pages.
- The browser image is documented for instruments (Sounds > INSTRUMENTS). Whether an effect shows it is unverified.

## Deliberate behaviour changes in 1.1
- Projects saved with 0.9/1.0 do not load into 1.1 (parameters were reorganised; state format differs).
- Vibe FX: delay time is logarithmic, feedback is 0-100 %.
- Dub Station: the Space-Echo skin (art, photo knob, VU meter) is gone, the SDK kit is used instead (it is in the git history).
  Panic is a plain on/off toggle that flushes on switching on; the old auto-resetting flash would need a hand-written skin with
  `ResetOnGestureEnd`.
- Mutable Vibe: filter morph and the unused ADSR of the two velocity slots removed; the "LPG Decay" modulation destination now
  works; envelope times and LFO rate use finer low-end steps; notes start sample-accurately.

## Release steps (not done yet)
1. Move the pin in `.github/workflows/release.yml` (both `@sha` and `tools_ref`) to the current `main` of
   `open-mpc/mpc-vst-plugins`.
2. Run the workflow with `dry_run: true`, then false (creates a **draft** release). Retire inputs are already set for the two
   renamed folders (Dub Station "Lukas - VST - Dub Station", Mutable Vibe "nachtaktiv303 - VST - Mutable Vibe MPC").
3. Install the draft's zip on the Live III and smoke-test: load, play, every page and Q-Link, save/reload a project. Optionally
   measure CPU with Open MPC's `tools/bench.sh` and commit the result as `bench.txt`.
4. Add `tested.json` entries (version 1.1.0, device, firmware, date), take real screenshots, publish the draft (creates the tag).
5. Open the catalog PR from the branch `nachtaktiv303-sdk-1.1` (summaries updated, name "Mutable Vibe", screenshots currently
   point at the browser image because the old preview PNGs were deleted; the catalog precheck wants real MPC page screenshots).

## Local checks that already passed
`tools/sdk_release.py` followed by `tools/catalog_check.py --catalog` on the six zips (armv7 + aarch64 per plugin): all OK, 0 warnings.

## Open questions for the Live III session
- Do the long macro names of Mutable Vibe fit the knob labels?
- Does the browser image show for effects, and for the instrument?
- Does the Dub Station Panic toggle feel right, or is the hand-written momentary skin worth it?
- Gen2 build: nothing has run on arm64 yet; only compiled and file-checked.
