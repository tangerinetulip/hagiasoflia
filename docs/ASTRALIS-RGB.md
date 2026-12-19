# Astralis per-key RGB

`src/astralis_rgb.c` + `src/astralis_effect.c` replace stock ZMK underglow (`CONFIG_ZMK_RGB_UNDERGLOW=n`).
Based on Astra's "reciprocal phosphor" prototype 0.1 (MIT, see `LICENSE-astralis-rgb`).
This repo is the Zephyr module (`zephyr/module.yml`: `cmake`, `kconfig`, `dts_root`), so no extra west project is needed.

| Zone | Colour | Behaviour |
|---|---|---|
| Left main | #FFB000 | animated 12-28% (30 s cycle) or static 20% |
| Right main | #91EAA5 | opposite phase |
| Left thumbs | #91EAA5 | fixed 22% |
| Right thumbs | #FFB000 | fixed 22% |

Pressed keys flare and fade over 700 ms. Hard cap 45% per channel. Brightness is scaled
by `CONFIG_ASTRALIS_RGB_BATTERY_SCALE` (25%) when not on USB power; the right half has no
USB stack and always counts as battery. Idle (`CONFIG_ZMK_IDLE_TIMEOUT`) blanks the LEDs; the
power rail is never cut (the OLED shares it). Static mode and finished flares stop the frame loop.

Keys (`&astrgb`, global, both halves): right encoder press = on/off; Adjust Q/W/E = low/dim/normal,
R = sync phase, A/S = static/animated. Commands are not saved; after a restart the defaults apply.

## Building the LED map (once)

1. Build with `CONFIG_ASTRALIS_RGB_DIAGNOSTIC=y` (the default in `config/Sofle.conf`) and flash both halves.
2. For each half: press its reset button once. Photograph the half from above (frame 1).
   Press one key on that half (Shift is harmless). Photograph again (frame 2).
3. Colour codes, both frames: red 0, green 1, blue 2, yellow 3, magenta 4, white 5.
   LED index = 6 x (frame 2 code) + (frame 1 code). Indices 0-5 are likely underglow (Sofle.dtsi comment).
4. Fill `led-map` in `boards/shields/Sofle/Sofle_L.overlay` and `Sofle_R.overlay` with
   `<index key-position thumb>` triples. Key positions are global (left 0-5, 12-17, 24-29, 36-42, 50-54; right 6-11, 18-23, 30-35, 43-49, 55-59; 42/43 are the encoder presses);
   thumbs are positions 50-59 (left 50-54, right 55-59). Unlisted LEDs use the main colour without flares.
5. Set `CONFIG_ASTRALIS_RGB_DIAGNOSTIC=n` and rebuild. A placeholder map fails at boot (LEDs stay dark), never crashes.

## Verification status (2026-12-19)

Renderer host tests pass (`tests/astralis/run.sh`). The Zephyr adapter was syntax-checked against
stub headers matching ZMK v0.3 signatures only; it has not been compiled with west or run on hardware.
