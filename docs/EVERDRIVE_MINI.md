# Corrected EverDrive GBA Mini test

The first v1.4.1 Mini test used a replacement bootstrap, SD driver and game/save
loader. The corrected backend retains slot. advance's UI, artwork, themes,
preferences and per-game choices, but fixes its hardware integration using
[Amoleo-OS's Mini/X5 approach](https://github.com/ValadAmoleo/Amoleo-OS), pinned
at `b7da734217d193bf255be27dc14034289856478d`.

## Boot, SD and native handoff

A checked Mini OS 1.16 image remains the boot file. Its original save recovery
runs before a hook replaces its browser with our frontend. The header and
all native startup, game-loading and save routines stay unchanged. The hook
loads `SLOTADV/MINI.BIN` at `08400000`, checks its size and game code, closes
the file/SD stream, snapshots native RAM/display state, then enters our CRT.
The frontend is padded to complete 512-byte sectors: native partial-sector
byte copies cannot safely write cartridge memory.

The frontend uses Krikzz's Mini SD SDK with Amoleo-OS's `diskAttach` addition.
A valid bootloader card-type note at `080000D0` attaches to the already-running
card; the SDK initializes only if that note is unavailable. SD reads into
cartridge memory or unaligned buffers use a bounce buffer. Every read checks
stream closure, including failures. Audio retains its existing channels.

EWRAM, IWRAM, VRAM, palette and native register state are saved at `08C00000`
and above, outside the existing artwork, favourites and theme caches. Snapshot
code lives in the validated frontend rather than consuming the small native
hook reservation. Returning restores native state before remounting the card.
Settings opens the original browser. Launch supplies the selected path and
lets the native menu select/load the game and restore/register its save.

Our per-game save-type and RTC choices remain available. On GBA launches the
bridge adjusts the native selected-game fields, then calls the original
registry writer, including its CRC. GB/GBC retain native emulator settings.
The bridge does not copy game-save data or maintain a second save journal.
The previous loader/save source and host tests are retained for history but
are not compiled or used by this backend.

## Files and compatibility

- Boot: `GBASYS/GBAOS.gba`, based on native Mini OS **1.16**. The original
  SHA-256 is `c6a8494d7c13e9fef4f96a09958d27eec1a63ccdef836e6e09b9399af30b8b39`.
  Other native versions are rejected by the build; offsets are not guessed.
- Frontend/preferences: `SLOTADV/MINI.BIN`, `SLOTADV/MINI.TXT`.
- Existing ROM, artwork, favourites, username and custom theme paths remain.
- GBA saves: `GBASYS/save`; GB/GBC containers: `GBASYS/emusave`.
- Bundled Jagoomba uses the native names `GBASYS/emu/gb.gba` and `gbc.gba`.
- RESTORE includes the unmodified Mini OS 1.16 boot file. No firmware flashing
  or original-menu rename is needed. B at boot bypasses a missing frontend.

Fonts, title/clock options, customizer support, mixed favourites and carousel
behaviour are unchanged. Mini still lacks GBA in-game menus and powered return.

## Validation

`tools/test_mini_native.py` executes the actual compiled ARM/Thumb bridge,
production snapshot/return assembly and the original Mini registry writer/CRC
in Unicorn. It overwrites all RAM/display memory between entry and return,
and covers all save/RTC choices, emulator delegation, B bypass, bad/missing/
truncated frontend files, SD/read/close/remount failures and failed registry
writes. SD/file access and DMA hardware are simulated; they are not real IO.
`tools/test_mini_disk.py` exercises the production FatFs adapter with simulated
SDK calls: warm-card attach, fallback init, aligned/unaligned/cart buffers and
error closure. `tools/test_mini_runtime.py` runs the compiled frontend and
bundled GB/GBC emulator in mGBA with frontend SD/RTC stubbed.

A physical Mini is still needed to confirm cold boot, real SD timing, saves
across power cycles, 32 MiB games, RTC and the original-menu link. The corrected
v1.4.1 Mini download is published as TEST for community hardware testing.
