# Lily58 ZMK config

ZMK firmware for a wireless Lily58 split keyboard with nice!nano v2 controllers and
nice!view displays. The keymap is set up for macOS and Keyboard Maestro (Meh and
Hyper chords). The PCB lives in [mpiekunk/Lily58n](https://github.com/mpiekunk/Lily58n)
under `Wireless/`.

- **Left half** is the central: it talks to the host over USB or Bluetooth.
- **Right half** is the peripheral: it only talks to the left half over Bluetooth.

## Keymap

![Keymap](draw/lily58.svg)

| Layer | How to reach it | What's on it |
|---|---|---|
| Base | default | QWERTY, sticky modifiers, Meh on Space hold, Hyper on the left thumb hold |
| Sym | `SYM` (one-shot, 2 s) | F-keys, numbers, symbols, brackets |
| Nav | `NAV` | arrows, word jumps, mouse keys, media, `MEH+…` hotkeys for Keyboard Maestro |
| Sys | `SYS` on Nav | Bluetooth profiles, USB/BLE output, bootloader |

The source is [`config/lily58.keymap`](config/lily58.keymap). After editing it, run
`make draw` to re-render the picture.

## Display

`nice_view_lite` (in [`display/`](display)) replaces the stock nice!view screen
with a simpler layout:

- **Left:** output (USB, or the Bluetooth profile and its state), battery,
  macOS modifiers (⌃ ⌥ ⇧ ⌘), the active layer's name, and WPM.
- **Right:** link to the left half, and its own battery.

The screen only redraws when something on it changes, and it never takes data
from the host (no clock or volume).

The modifier boxes show what the Mac receives. So Meh and Hyper light several
boxes, and typing a shifted symbol such as `!` flashes ⇧ for a moment.

## Building

You need Docker and `make`. The toolchain runs in a container, so nothing else
gets installed on the host.

```bash
make
```

The first run builds the image and fetches ZMK, Zephyr and their modules
(a few minutes). After that, builds are incremental. Firmware goes to `firmware/`:

| File | Flash it to |
|---|---|
| `lily58_left.uf2` | left half |
| `lily58_right.uf2` | right half |
| `settings_reset.uf2` | either half, to wipe its Bluetooth bonds and split pairing |

Other targets (`make help` lists them all):

| Command | Does |
|---|---|
| `make left` / `make right` | build one half |
| `make PRISTINE=1` | clean build (what CI runs) |
| `make draw` | re-render `draw/lily58.svg` from the keymap |
| `make bump` | move every ZMK/Zephyr pin to the head of the ref it tracks |
| `make sync` | re-fetch the workspace to match the pins |
| `make shell` | shell inside the build container |
| `make clean` | delete build output (keeps the fetched workspace) |

CI builds every push to `master` and every pull request. The firmware is
attached to each run as the `firmware` artifact.

## Flashing

1. Connect the half over USB.
2. Double-tap its reset button, or press `FLASH` on the Sys layer. A drive
   called `NICENANO` appears.
3. Copy that half's `.uf2` onto the drive. It reboots by itself when done.

Flash both halves after any change that touches the display or split
settings. A keymap-only change only needs the left half.

If the halves stop pairing, flash `settings_reset.uf2` to both, then flash
the normal firmware back and reset both halves at the same time.

## Updates

ZMK rarely makes releases, so this repo follows ZMK `main` with every commit
pinned in [`config/west.yml`](config/west.yml) using
[pin-west](https://github.com/urob/pin-west). That keeps builds reproducible.

- **Monthly**, the `Bump west pins` workflow moves the pins forward. It only
  opens a PR if the bumped firmware builds, and that PR has the firmware
  attached so you can test it before merging.
- **Monthly**, Dependabot bumps the pinned GitHub Actions and Docker image
  digests.
- **Zephyr upgrades are manual.** Move the `zephyr` pin together with the
  `zmk-build-arm` tag in the [`Dockerfile`](Dockerfile).

## Layout

```
config/    keymap, Kconfig settings, west manifest (the pins)
display/   nice_view_lite shield (an out-of-tree Zephyr module)
draw/      keymap-drawer config and the rendered SVG
Makefile   every build command, all run in Docker
Dockerfile the build environment
```

`zmk/`, `zephyr/`, `modules/` and `.west/` are created by the build and
gitignored.
