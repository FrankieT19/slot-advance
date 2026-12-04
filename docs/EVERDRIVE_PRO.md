# EverDrive GBA Pro local port

Research and first local test: 4 December 2026. Based on published slot. advance
v1.2.4 (`a2a2fe9e0e620d07313c6212934198cb0b4fefdb`), without the experimental
favourites or high-frame-rate carousel branches. Nothing has been published.

## What is available

- [Official Pro manual](https://krikzz.com/pub/support/everdrive-gba/pro-series/ed-gba-pro-manual.pdf)
  documents installation, cartridge settings, the in-game menu and saving.
- [Official firmware downloads](https://krikzz.com/pub/support/everdrive-gba/pro-series/firmware/)
  currently list v26.1026 as the newest release.
- [Krikzz's Pro development sources](https://github.com/krikzz/gba-pro-pub)
  provide an MIT-licensed C SDK for the MCU FIFO, filesystem, RTC, cartridge
  configuration, save handlers and memory transfers. Inspected commit:
  `cb1dc20e8a642469f2c089126e8c49ea50822e6e`.
- [EDLINK](https://github.com/krikzz/EDLINK) contains the official desktop-side
  launch protocol. Its v26.1026 launch command helped identify the native
  game-preparation and start functions. Inspected commit:
  `44ed62d6af1c75a9b6a41e3cdef536dd0b205d55`.
- [The earlier GBA SDK](https://github.com/krikzz/gba-ed-pub),
  [everdrive-cfw](https://github.com/shinyquagsire23/everdrive-cfw) and
  [Warp Drive](https://github.com/sergiosmartdesign/Warp-Drive) are useful
  references for earlier carts. Warp Drive explicitly targets the Mini;
  everdrive-cfw replaces the older GBASYS/GBAOS.gba menu.

I did not find a published open-source Pro OS replacement or full source for its
stock menu, MCU firmware or FPGA image. The Pro SDK is hardware access code,
not a complete open-source OS. Its `ed_app_start` function is declared but has
no implementation in the published SDK revision inspected here.

The Pro is not a drop-in Mini target. The Mini's direct SD interface differs
from the Pro's MCU-serviced filesystem and two-bank memory arrangement. Sharing
the frontend is practical; reusing a Mini hardware driver is not sufficient.

## Port design

The shared DS Style-derived renderer, font, three shelves, artwork format,
navigation controller, themes, animations and sounds run in a separate Pro
payload. The hardware adapter uses the official Pro SDK. No Omega-specific
register writes or game patches are used on the Pro path.

The installer patches the SD file `edgba/syscore/menu.dat`. It checks the exact
v26.1026 stock menu SHA-256 before proceeding and retains a verified original
copy at `SLOTADV/original-menu.dat`. It ships a patch and the new payload, not
Krikzz's menu binary. It does not flash the MCU or FPGA.

The hook enters slot. at the native file-browser boundary, after stock startup
initialisation/save recovery. In-game-menu dispatch remains native. To launch
a game, slot. writes a checksummed request into system PSRAM and soft-resets
through the stock CRT. The hook calls the same native prepare/start functions
used by the official remote-launch path. Save configuration, game patches,
save paths and emulator loading remain the native loader's responsibility.

This preserves the stock save implementation by design. It is not evidence
that saving has passed hardware testing: launch, return, subsequent launches
and power-cycle persistence must be checked on the actual cartridge.

On a reported native game return, the payload compares the saved game path with
the native active-ROM path before replaying the eject animation. A cold boot
does not replay it. GB/GBC path reporting must also be confirmed on hardware.

Select (or B on the GBA shelf) opens the original file browser. This first test
uses a power cycle to get back from that browser. The stock in-game hotkey/menu
are used, rather than Omega's Hold Select and Start+Select modifications. Set
the clock and native cartridge options through the original menu. GB/GBC use
the user's installed native EverDrive emulators, not the Omega Goomba build.
The loading ring is currently a static hand-off frame; native loading may
replace it with its own progress display. These are first-port limitations.

## Version-pinned bridge

Original menu: 76,964 bytes, SHA-256
`cb7d312169fdd05c9c1a88db5ea94a7bb8b456bd9f53bc2c7062f2a1ee41faf7`.
The profile and installer reject other versions; addresses below are not a
supported public ABI.

| Item | Address / range |
| --- | --- |
| Native normal-browser call | menu offset `0x28a` |
| Relocated native browser | Thumb `0x02006011` |
| Relocated native prepare | Thumb `0x02003071`, arguments `(path, 1)` |
| Relocated native start | Thumb `0x02003275`, argument `(1)` |
| Appended ROM hook | `0x08014000` onwards |
| Header veneer | menu offsets `0xc4`–`0xcf` |
| Checksummed request | RAM1 offset `0x60000` |
| Frontend payload | RAM1 offset `0x400000`, at most 2 MiB |
| Five artwork caches | RAM1 `0x770000`–`0x78e000` |
| 512-entry file table | RAM1 `0x7a0000`–`0x7ad000` |
| Native battery-save cache, untouched | RAM1 `0x7e0000`–`0x800000` |

The native CRT runs twice: from cartridge ROM, then from relocated EWRAM.
Its entry is unchanged. The browser-call veneer passes native main's preserved
boot mode from r5 to the hook in r0, then jumps back to ROM so appended C code
does not execute inside the native cleared BSS. No native work RAM is reserved.
The payload has its own CRT; native calls always restart the stock CRT first.
Static memory limits and reserved regions are checked during the build.

The shared frontend's current limits remain 512 games per shelf and filenames
shorter than 100 bytes, including the extension. The Pro directory API reports
up to a 16-bit directory count. File records are staged/sorted in work RAM and
transferred in one batch to avoid thousands of MCU round trips on shelf scans.

## Build and checks

Windows, Python with Pillow, devkitPro gba-dev:

```powershell
python tools/build_everdrive.py --converter "path/to/Label Converter.exe"
python tools/test_everdrive_install.py --package dist/everdrive-pro --stock-menu path/to/original/menu.dat
python tools/test_everdrive_bridge.py --package dist/everdrive-pro --stock-menu path/to/original/menu.dat --core path/to/mgba_libretro.dll
python tools/test_everdrive_payload.py --core path/to/mgba_libretro.dll
python tools/test_everdrive_filesystem.py --tcc path/to/tcc
```

The stock menu used for verification is extracted locally from the official
v26.1026 firmware; it is not committed or included in the package. Existing
`tools/build.py --target all` still builds both Omega targets.

Checks cover real install/restore, wrong-version rejection, preservation of
existing save/username files, real patched native CRT relocation, boot-mode
dispatch and launch arguments, the payload CRT/UI, single-file filesystem
virtualisation and the shared frontend regression suite. Emulator tests mock
the MCU/native loader; they cannot establish physical save correctness, SD
latency, game compatibility or clean hardware transitions. Reports are kept
under `work/everdrive-pro`, `preview` and `validation` in the local checkout.

First hardware checks: boot/shelves/artwork, settings persistence, one GBA
launch/return/eject, saved progress after launching another game and after
power-off, GB/GBC launch/save/return, native menu access, and installer Restore.
Use copied saves for this initial hardware test.
