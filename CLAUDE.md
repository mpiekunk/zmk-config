# CLAUDE.md

ZMK config for a wireless Lily58: nice!nano v2 (nRF52840), nice!view, macOS host.
The left half is the split central, and the right half is the BLE peripheral.
Read [README.md](README.md) first for the user-facing picture.

## Build and verify

- Every command goes through `make`. It runs inside the Docker image from
  `Dockerfile`, which CI also uses. Don't install or run `west`, the Zephyr SDK
  or keymap-drawer on the host.
- `make PRISTINE=1` is the CI build. Run it before calling any firmware change
  done. A non-pristine build can hide Kconfig or CMake changes.
- No tests exist. The only verification available here is a clean build and its
  output. Anything visual or wireless needs the user to flash it and check it on
  the keyboard, so say that instead of claiming it works.
- Expected, harmless warnings:
  - the KSCAN deprecation notice from upstream;
  - on the right half, a `ZMK_USB` unsatisfied-dependency warning that comes
    from the nice_nano defconfig.
- Rough flash use is 52% on the left half and 43% on the right. A large jump
  means something pulled in more than intended.

## Pins (config/west.yml)

- pin-west manages the pins. Each pinned project has a trailing comment naming
  the ref it tracks, and `make bump` moves it to that ref's head.
- Never hand-edit the block between `--- imported projects pinned by pin-west`
  and `--- end of imported projects`.
- The `zephyr` entry overrides ZMK's own and uses a `name-allowlist` to skip
  modules that an nRF52840 build never uses. If a new feature needs another
  module, extend the allowlist.
- A Zephyr version change is deliberate. Move the `zephyr` ref and the
  `zmk-build-arm` tag in `Dockerfile` together. Dependabot only takes digest
  updates for that image.

## .gitignore

The west workspace (`zmk/`, `zephyr/`, `modules/`, `.west/`) sits in the repo
root. Its ignore patterns are anchored with a leading `/` on purpose. Unanchored,
`zephyr/` also matched `display/zephyr/`, so `module.yml` never reached git and
CI broke while local builds passed. When you add a file, check
`git check-ignore -v <path>`.

## Keymap (config/lily58.keymap)

- After any keymap change, run `make draw` and commit `draw/lily58.svg` with it.
  `draw/config.yaml` maps custom behaviors to labels. Add new behaviors to its
  `raw_binding_map`, or the SVG shows the raw binding.
- The `display-name` of each layer is drawn in montserrat_26 on a 68 px wide
  canvas. "Base" already takes 64 px, so keep names to about 4 characters.
  Longer names wrap and get clipped.
- Bindings meant for Keyboard Maestro use `MEH(...)` and `HYPER`. Before
  reusing a combo, check whether it's already taken.

## Display (display/)

The `nice_view_lite` shield is an out-of-tree Zephyr module, passed in with
`-DZMK_EXTRA_MODULES` in the Makefile. It targets ZMK main on Zephyr 4.1 with
LVGL 9.

- **Panel:** 160x68 Sharp memory LCD, read in portrait. It's drawn as three
  68x68 L8 canvases, each rotated 270°, and only the first 24 rows of the
  bottom canvas are visible. `widgets/util.h` has the map.
- **Text width:** nothing checks it at build time. Measure new strings against
  the 68 px width before adding them.
- **Redraws:** draw only when a value changes. The right half should redraw
  almost never, because power matters more there.
- **VCOM inversion:** keep `serial-vcom-inversion` in the overlay. The memory
  LCD needs it for longevity, even though ZMK's display code doesn't care.
- **Modifiers** come from the HID report, so implicit modifiers show too.
  Showing explicit modifiers only would be a one-line change in `central.c`.
- **Kconfig defaults** in `Kconfig.defconfig` are copied from ZMK's own
  `nice_view` shield. When a ZMK bump changes that shield, compare against it.

## Repo rules

- `origin` is mpiekunk/zmk-config. Nothing gets pushed to zmkfirmware or any
  other upstream.
- Work on a branch, merge through a PR. CI (`Build firmware`) must pass.
- The PCB repo is separate: mpiekunk/Lily58n (`Wireless/`). Pin and jumper
  questions about the display hardware belong there, not here.
