# Per-game save types and Apotris

## Current save-type support

EverDrive Pro exposes its native per-ROM configuration through Settings >
EverDrive menu. Select the GBA file, choose Configure, and select its save type.
The original firmware keeps ROM configuration in the game's `edgba/gamedata`
directory. slot. advance delegates preparation to that original loader; it
does not replace the GBA save-type field. Its only hardware override is the
separate Tilt-off guard for GB/GBC emulators.

Reference: [Krikzz's Pro manual](https://krikzz.com/pub/support/everdrive-gba/pro-series/ed-gba-pro-manual.pdf),
ROM file menu, ROM configuration and System folder sections.

Omega and Omega DE retain the DS Style per-game save-type override machinery:
`Check_mde_file` and `Make_mde_file` in `source/GBApatch.c`, and
`Get_saveMODE` in `source/ezkernelnew.c`. The native settings are Auto, SRAM,
EEPROM 8K, EEPROM 512, Flash 64K and Flash 128K. A 16-byte `<ROM stem>.mde`
file in `SYSTEM/SAVER` stores the selection in its first byte. The active slot.
launch path reads this override before applying its chosen Clean/Addons mode.

The slot. GBA boot-options screen does not currently expose Save type. Adding
a row there can reuse the native persisted override; it should not introduce
another competing save database or rewrite existing game saves. Calling the
legacy helper directly from a drawing screen is unsuitable: it changes the
working directory and uses the live `pReadCache` framebuffer as scratch. A UI
adapter should bound and validate the 16-byte read and preserve the UI state.

GB/GBC emulator save formats are a separate matter. These GBA save-type
overrides must not be offered as arbitrary conversions for emulator saves.

## Apotris report

The report on the EverDrive announcement uses the wording "boot with addon".
That option exists on slot. advance's Omega/DE builds as well as DS Style;
it is not the name of an EverDrive setting. The post also has Omega users
commenting, so the post title does not identify the reporter's cartridge.

The DS Style thread contains an earlier report that Apotris fails with addons:
[page 17](https://gbatemp.net/threads/ds-style-a-nintendo-ds-inspired-custom-kernel-for-ez-flash-omega-omega-de.680565/page-17).
This supports an add-on compatibility hypothesis, not a verified diagnosis of
the new report. On Omega/DE, the existing workaround is Clean boot through
Settings > Boot mode or the GBA B-button boot-options screen. That bypasses
addon features, including the in-game menu and hold-return. Boot mode is
currently a global slot. preference.

EverDrive's closest diagnostic comparison is the original menu's Start Safe,
which disables cheats and its in-game menu. slot.'s normal Pro launch explicitly
uses the native Normal mode; no game-specific Safe selection is exposed in its
carousel. A confirmed Pro issue needs the exact Apotris version and comparison
with the stock menu's Normal and Safe launches before changing that path.

The [official Apotris downloads](https://akouzoukos.com/apotris/downloads)
currently list v4.2.0. Earlier v4.0.2 notes include fixes for Quick/Fast boot on
EZ-FLASH and EverDrive; those are not evidence that the addon issue is fixed.
The [official FAQ](https://github.com/akouzoukos/apotris/wiki/FAQ) describes
SRAM/FRAM saving. Its GitHub repository currently hosts information/issue
tracking, not the latest game's source. No physical cartridge compatibility
claim or Apotris-specific firmware patch was made in this audit.
