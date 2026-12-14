# EverDrive GBA Pro local firmware port

Updated 14 December 2026. Based on published slot. advance v1.2.4,
commit a2a2fe9e0e620d07313c6212934198cb0b4fefdb. Nothing published.

## Research and correction

[EverFront](https://github.com/nelynes/everfront), inspected at commit
da1ad15fc233fc59a0eb21bd50052474e11d7df7, provides a working Pro reference.
Its [launch source](https://github.com/nelynes/everfront/blob/da1ad15fc233fc59a0eb21bd50052474e11d7df7/src/launch.c)
accesses the ROM database through efu:edgba/syscore/rom-db.dat and reads
in-game-menu pieces from resident menu RAM. Its current IGM support checks
26.0127 and disables that feature on other firmware versions.

The earlier installer incorrectly assumed edgba/syscore/menu.dat was an SD
file. The supplied card layout (edapp, gamedata, sysdata, themes) is consistent
with firmware core files being accessed through the cartridge's efu: interface.
Creating an SD syscore directory is not the solution.

The final target is a default power-on frontend with the native in-game menu.
The package therefore contains a custom EFU update, not a manually launched
frontend or Mode-A setup. The standalone bootstrap experiment is not shipped.

## Boot, games and native in-game menu

### Hardware boot investigation

The first installed build stalls at the native theme wallpaper on hardware,
including after a power cycle. The exact stopping point has not yet been
observed. The next local boot-test build moves the hook and its MCU driver
into IWRAM before transfers, instead of executing them from cartridge PSRAM
while asking the MCU to modify that memory. The frontend driver also runs
from IWRAM, and its FCI writes mask/restore IRQs. This removes an untested
hardware assumption; it is a candidate fix, not a confirmed diagnosis.

The ROM loader at 0x08014000 copies the hook image from 0x08014100 to
0x03004000, beyond native static data ending at 0x030038c8 and below the
reserved stack boundary 0x03007000. The loader preserves the native return
address, r0 boot mode and callee-saved registers. Link-time checks enforce the
region limits and reject mutable hook static storage.

Temporary numbered screens mark hook entry, mailbox write, file open/size,
payload transfer/close/window verification, frontend entry, MCU initialisation
and library loading. Missing/corrupt-size files and invalid payload mappings
show a code instead of silently falling back. B reboots through the native CRT
into the original menu. No diagnostic files are written to the SD card.

Only the menu.dat entry inside official firmware is patched. Its normal browser
boundary enters slot. Native startup/save recovery, game preparation, saves,
patches, emulator dispatch and SST dispatch stay native. The frontend component
is SLOTADV/FRONTEND.BIN on SD, loaded into RAM1 at 0x08400000.

The native launch argument was corrected from 1 (Safe) to **0 (Normal)**.
Safe bypasses the native IGM installer. The emulator test now enters the REAL
native mode/IGM dispatcher and checks that Normal reaches the installer;
a separate case checks SST dispatch still enters the original in-game menu.
EverFront's reconstructed launch/save/IGM implementation was not copied.

On a reported game return, a matching active ROM path allows the eject replay.
Cold boot does not eject. Physical return behaviour, including GB/GBC paths,
still needs testing. GB/GBC use the user's installed EverDrive emulators.

The DS Style-derived renderer, font, three shelves, navigation, themes, artwork
and sounds are retained. Experimental favourites/high-frame-rate changes are
not included.

## Firmware integrity

Input is the exact [official v26.1026 EFU](https://krikzz.com/pub/support/everdrive-gba/pro-series/firmware/edgba-pro-fw-v26.1026.efu).
Full SHA-256: c44b70a569a3df904c23488c94670ea5b8fce1b264b009378d18ee50e5f7467f.
Menu SHA-256: cb7d312169fdd05c9c1a88db5ea94a7bb8b456bd9f53bc2c7062f2a1ee41faf7.
Other inputs are rejected.

The parser checks the Pro magic, 64-byte header, entry counts, body length,
header CRC-32 (first 28 bytes), body CRC-32, each file's size/CRC-32, names and
16-byte FF alignment. The original EFU round-trips byte for byte. Repacking
changes only menu.dat and dependent length/CRC fields. Every non-menu entry,
including MCU, FPGA, ROM database and themes, is checked byte for byte.
The original EFU is included separately under RESTORE.

The tools construct/verify files locally and never flash hardware. The first
package was accepted by the normal EverDrive updater, but stalled at startup.
This boot-test package still needs a physical installation and boot test.

## Pinned ABI and memory

These are private v26.1026 addresses, not a supported public ABI.

| Item | Address |
| --- | --- |
| Browser call | menu offset 0x28a |
| Veneer, native r5 boot mode passed to r0 | offsets 0xc4 through 0xcf |
| Native browser | Thumb 0x02006011 |
| Native prepare | Thumb 0x02003071, arguments (path, 1) |
| Native start | Thumb 0x02003275, argument **0** |
| Native mode/IGM dispatcher | Thumb 0x0200a345 |
| ROM hook loader | ROM 0x08014000 |
| Hook image storage / execution | ROM 0x08014100 / IWRAM 0x03004000 |
| Checksummed mailbox | RAM1 offset 0x60000 |
| Frontend | RAM1 offset 0x400000, maximum 2 MiB |
| Artwork cache | RAM1 0x770000 to 0x78e000 |
| File table | RAM1 0x7a0000 to 0x7ad000 |
| Native save cache, untouched | RAM1 0x7e0000 to 0x800000 |

The original CRT entry is unchanged. The native CRT relocates into EWRAM;
the veneer enters the ROM loader, which relocates the hook into IWRAM before IO.
Native operations restart the native CRT first. The patched menu remains
within its 256 KiB reservation. Frontend limits remain 512 games per shelf and
filenames shorter than 100 bytes including extension.

## Build and tests

Windows, devkitPro gba-dev, Python with Pillow:

~~~powershell
python tools/build_everdrive.py --firmware path/to/edgba-pro-fw-v26.1026.efu --converter "path/to/Label Converter.exe"
python tools/test_everdrive_firmware.py --original path/to/edgba-pro-fw-v26.1026.efu --package dist/everdrive-pro-firmware
python tools/test_everdrive_bridge.py --stock-menu path/to/original/menu.dat --core path/to/mgba_libretro.dll
python tools/test_everdrive_payload.py --core path/to/mgba_libretro.dll
python tools/test_everdrive_filesystem.py --tcc path/to/tcc
~~~

Tests cover EFU round-trip/corruption checks, exact non-menu preservation,
stock restore identity, cold boot entering the frontend, real native CRT,
Normal-mode IGM setup, native SST dispatch, frontend CRT/UI and the filesystem
adapter. MCU/loader calls are mocked in emulator tests: physical save
correctness, SD timing, firmware acceptance and transitions still need testing.

First hardware checks: install, power-cycle into slot., native L+R menu in a
supported GBA game, saves after another game and power-off, return/eject,
GB/GBC launch/save/return, and stock restore. Use copied saves initially.

## Sources

- [Official Pro manual](https://krikzz.com/pub/support/everdrive-gba/pro-series/ed-gba-pro-manual.pdf)
- [Official Pro SDK](https://github.com/krikzz/gba-pro-pub), MIT,
  commit cb1dc20e8a642469f2c089126e8c49ea50822e6e.
- [EDLINK](https://github.com/krikzz/EDLINK),
  commit 44ed62d6af1c75a9b6a41e3cdef536dd0b205d55.
- [Earlier SDK](https://github.com/krikzz/gba-ed-pub),
  [everdrive-cfw](https://github.com/shinyquagsire23/everdrive-cfw),
  [Warp Drive for Mini](https://github.com/sergiosmartdesign/Warp-Drive).
  Mini SD/register drivers are not interchangeable with the Pro MCU API.
