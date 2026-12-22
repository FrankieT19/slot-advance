# EverDrive GBA Mini test build

This backend is an experimental build, not yet tested on hardware. The Pro firmware bridge
and its MCU API are not used on the Mini.

The original Mini bootloader reads `GBASYS/GBAOS.gba`, with an initial 128 KiB
limit. Our small bootstrap mounts the FAT32 card, reads `SLOTADV/MINI.BIN` into
PSRAM at `08400000`, and enters its CRT. The full frontend shares the Pro's
carousel, caching, favourites and rendering code, with Mini-specific settings,
RTC, block device and game loading adapters. Keep the stock OS as
`GBASYS/STOCK.GBA` for Settings > EverDrive menu. Neither installation nor
removal writes cartridge firmware.

The cartridge and save routines are adapted from [Warp Drive by Sergio
Ayala](https://github.com/sergiosmartdesign/Warp-Drive), pinned at
`1a0ce7ab4fd9c52b27d179b0ca93d9458c0c419a`. See the original file hashes,
adaptations and GPL licence in `platform/everdrive-mini/vendor`. The official
[Mini SDK](https://github.com/krikzz/gba-ed-pub) provides the register reference.
No Warp Drive UI or artwork is included.

## Features and paths

- Shared GBA, GB and GBC shelves, mixed favourites, remembered shelf and position.
- Thin/Chunky fonts (Chunky default), optional titles and clock, username footer,
  sounds, animations, wrap, realistic/flat carts and all four appearances.
- The same `SYSTEM/SLOT` label BMPs and `THEME.BIN` as the other cartridges.
  Theme Studio includes a Mini profile using the actual firmware renderer.
- Native Mini save paths: `GBASYS/save/<stem>.srm/.eep/.fla` and
  `GBASYS/emusave/<stem>.srm`. These are not the Pro or Omega save paths.
- Frontend preferences: `SLOTADV/MINI.TXT`. Mini-specific per-game save type
  and RTC overrides: `SYSTEM/SLOT/MINI/GAMES`. Other cartridges' per-game
  addon preferences are deliberately not interpreted as Mini RTC preferences.
- 512 games per normal shelf, up to 1,536 favourites, maximum GBA ROM size
  32 MiB. The shared frontend limits filenames to 99 bytes and paths to 255.
- Generic Jagoomba Color v0.5 with 32 KiB SRAM and SGB borders disabled.
  Its L+R menu remains available. Power off/on returns to the frontend.

There is no native GBA in-game menu, save state engine, hold-to-return hook,
eject-on-return animation or Pro-specific hardware settings on this backend.
The user explicitly accepted omitting Pro features. Save transfers remain
manual, and emulator SRAM formats need checking before moving between cores.

## Launch and save safety

Startup recovers the previous game's save and settles the native
`GBASYS/sys/registery.dat` and private journal. Unresolved, damaged or
unwritable records block subsequent launches. The original Mini OS's registry
format is retained, including its spelling. An old registry `.bak` is never
resurrected as a new pending game.

Preflight validates the ROM, maps its FAT extents, detects save/RTC signatures,
loads and verifies its existing save, then writes verified pending records.
Only after the cartridge contains the target game's save can those records
identify that game. This ordering prevents failed ROM loading from backing
up the previous game's data under the new game's filename.

The destructive streaming phase runs entirely from IWRAM. A 512-run map and
a sector bounce buffer live in RAM. Upper PSRAM is mapped through the lower
16 MiB window to avoid the cartridge registers. A read failure after streaming
starts halts black in RAM; it cannot return to overwritten frontend code.
SD transfers use DMA3 and timers 2/3, leaving the frontend's audio channels free.

## Validation and hardware test

`tools/test_mini.py` runs real FatFs against an in-memory SD and simulated
cartridge, including stock-registry interoperability, EEPROM/SRAM/Flash
transfers, signature boundaries, fragmented maps, 32 MiB loading, odd lengths,
emulator appending across a PSRAM bank, and failed reads/writes/restores.
`tools/test_mini_runtime.py` runs the real frontend CRT and Jagoomba in mGBA;
frontend SD/RTC are stubbed. `tools/test_theme_preview.py` compares RGB555
framebuffers from native preview DLLs and ARM rendering. The existing Pro
frontend regression suite still covers the shared shelf/cache code.

None of these substitutes for a physical Mini. Before broader distribution,
test a backed-up FAT32 card for cold boot, both font styles, labels/themes,
save changes surviving power cycles, all save types including 512-byte EEPROM,
32 MiB ROMs, RTC games/date setting, the original-menu link, and saves after
switching between the original menu and slot. advance. Distribute this port
only as a test build until those checks pass.
