# PandaKB Sofle OLED — USB-first recovery

## Apply
Start on a clean custom branch in the new fork. This overlay is based on vendor commit `1eb5e357988885dc58f82d2494f7e94bc289d01e` and your archived local modifications. Extract into the repository root (the directory containing `build.yaml`), not the inner config directory. Do not overwrite uncommitted changes. Run `python scripts/check-sofle-baseline.py`; if any DIFF, inspect `git diff` and upstream changes before committing. The check compares HEAD, so run before committing. Then run `python scripts/validate-sofle.py` and `git diff --check`. Review `git diff` and new files. Commit and push to trigger the existing Actions workflow.

## Scope and design
- Restored five layers from the supplied Studio export using the reconstructed keymap; preserved conditional Adjust, reserved layers and old encoder rotation definitions. Checked 300 behavior types and layer targets against the export. Numeric HID and other behavior parameters have not been independently exhaustively revalidated. Studio may override compiled defaults; do not reset settings until backups are verified.
- Disable automatic deep sleep on both halves, keep RGB active during idle and USB changes, blank OLED after ten minutes to reduce burn-in. Remove contradictory per-half idle settings. Keep other hardware, radio and Studio settings as in archived source. Increased battery consumption expected. Split BLE transport is suggested by the shield files, not proven electrically.
- Keep the existing display module and its default animations for this first diagnostic build; no speculative widget settings, runtime switching or dependency upgrades. Existing manifest has moving refs; pin after a successful build using `west manifest --freeze` in the build workspace and record the resolved revisions. Do not substitute unverified SHAs. Existing Actions workflow is retained, not included as an override.
- Build only the OLED central and peripheral targets. No settings-reset target in normal builds. Keep original factory firmware and raw Studio exports privately. The archived source has a separate regular-file shield fallback keymap; leave it unchanged because user config is the intended override.

## Build and validate
GitHub Actions: enable workflows on fork; choose Build ZMK firmware and custom branch. Download both UF2 files from successful run. Local: use existing ZMK v0.3 toolchain/workspace, update manifest, then from ZMK app use `west build -p -b nice_nano_v2 -d build/sofle-left -S studio-rpc-usb-uart -- -DSHIELD="Sofle_L nice_oled" -DZMK_CONFIG=/absolute/path/to/fork/config -DZMK_EXTRA_MODULES=/absolute/path/to/fork` and corresponding right build without `-S`, with `-d build/sofle-right` and `-DSHIELD="Sofle_R nice_oled"`. Paths are examples; confirm module discovery in logs. Inspect both generated `zephyr/.config` files; pass them to `python scripts/validate-sofle.py PATH_LEFT PATH_RIGHT`. If build or settings differ, investigate before flashing.

## Flash and test
Keep original UF2 files. Power off/disconnect USB and battery power as applicable before unplugging or reconnecting TRRS. Flash matching UF2 to each controller in bootloader mode; do not use settings reset. Check Studio, QWERTY/Dvorak, all other layers, encoder rotations, BLE and RGB. Test first key on each half after 10, 15 and 30 minutes; OLED should blank but keyboard and RGB should remain active. Check saved RGB state if one half stays dark; test explicit RGB on using Studio on an unused position rather than changing existing bindings silently. If right latency persists, investigate BLE connection intervals and power state. Roll back with known-good paired firmware if needed.

## OLED follow-up
Use https://github.com/mctechnology17/zmk-nice-oled for documented widget options for the resolved module revision. Prefer active layer, output/profile, modifiers, WPM, battery. Test changes in a separate branch; runtime page switching is not supplied here and requires verification of the module API and potentially custom behavior and split synchronization. Preserve display blanking. See https://zmk.dev/docs/config/displays and https://zmk.dev/docs/config/underglow.

## Studio backup
Keep the original CLI export ZIP offline. Repeat the read-only `keymap get-keymap`, `behaviors list-all-behaviors`, `keymap get-physical-layouts`, and `core get-device-info` commands used to produce the supplied export. Reconcile changes into source and verify each position before resetting persistent settings. No automatic conversion tool is included.

## Verification limits
Static checks only; no Zephyr compilation, GitHub run, hardware test or access to the new fork. No guarantee of dependency compatibility or resolution of symptoms. Do not flash failed/unverified builds.
