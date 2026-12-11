# Vibe FX

**A native Akai MPC OS insert effect — drive, chorus, reverb and tape delay in one slot.**
Version **1.1.0**.

Vibe FX is a VST2 multi-effect that runs **inside MPC OS** — no bridge, no background app. Drop it on
a track as an insert; it turns with the Q-Links and saves with the project, with its own native MPC
touchscreen pages.

**The real star here is the reverb.** It's a lush, custom FDN hall tuned for depth and musicality —
to our ears a genuinely *beautiful* space that sits better in a mix than the stock Reverb Pro. That
tail is the reason Vibe FX exists; the drive, chorus and tape delay are the band around it. 😉

> Built with Akai's [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk).

## What's in it

A fixed, musical signal chain (not freely routable — by design, so it fits one insert slot):

```
IN → DRIVE → CHORUS → (dry) ─┬─→ REVERB × send ─┐
                             └─→ DELAY  × send ─┴─→ OUT
```

- **Drive** — tape-style saturation front-end.
- **Chorus** — Juno-style stereo BBD chorus (rate / depth / mix).
- **Reverb** — the centrepiece: a beautiful custom FDN hall (decay, damping, high-pass, pre-delay) on
  its own send, voiced to outshine the stock Reverb Pro.
- **Tape delay** — one Division selector (Free, or a tempo-synced note value incl. dotted), bipolar tone (LP ↔ feedback HP),
  feedback with a safety cap, on its own send.

Two touchscreen pages — **REV/DLY** (reverb and delay) and **DRV/CHO** (drive and chorus) — with a matching Q-Link map.
On an MPC Sample the effect runs as a Knob FX (Rev Send, Dly Send, Drive; with SHIFT: Decay, Feedback, Chorus).

![Reverb / Delay page](preview_1.png)

## Status

Version 1.1 is the first release built with the official SDK, for both processor families
(`arm32` for MPC X, Live, Live II, One, Key and Force; `arm64` for MPC Live III, XL and later).
Earlier versions (0.9, 1.0) were community ports for MPC OS 3.9.x and Gen1 only.

Insert effects receive **no MIDI** on MPC OS, and `ppqPos` resets to 0 on every transport stop, so
tempo-sync follows the host tempo but there is no "double-stop kills the tail" trick: a single stop
simply lets the tail ring out as the input stops.

See `tested.json` for the devices each version has been verified on.

## Install

Needs **MPC OS 3.10.1 or later**, with **Preferences > Enhancements (Beta) > Enable Enhancements** and
**External Plugin Support** switched on.

1. Download the zip from the [latest release](../../releases/latest) and unzip it.
2. Copy the folder `nachtaktiv303 - VST - Vibe FX` into a folder named exactly `VST2 Plugins` at the root
   of a USB stick, SD card or the internal drive.
3. The effect appears under **External Plugins** when you add an insert to a track.

## Build

```sh
git clone --recursive https://github.com/nachtaktiv303/mpc-vst-vibe-fx
cd mpc-vst-vibe-fx
python3 vendor/mpc-plugin-builder-sdk/tools/build.py .
```

The build downloads the Zig cross compiler on first use and writes
`build/nachtaktiv303 - VST - Vibe FX/` (both `.so` files, skins, `plugin.json`). The SDK's host
simulator checks the plugin before the build finishes.

## Credits & licence

All DSP is first-party code — see [`src/VENDORED.md`](src/VENDORED.md). The algorithms gratefully
build on prior art, credited there: a Dattorro-derived FDN reverb, an Airwindows-inspired tape delay,
a Roland-Juno-style chorus and a tanh saturation. No third-party code is included.

Port, MPC integration and skin: **nachtaktiv303**. Released under the MIT License — see
[`LICENSE`](LICENSE). Unofficial and non-commercial.
