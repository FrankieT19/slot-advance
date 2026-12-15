slot. advance - EverDrive GBA Pro local test

Replace BOTH the EFU and SLOTADV/FRONTEND.BIN with this build's files.
Normal startup and return screens stay black until the slot transition.
At an actual frontend loading error, B restarts the original EverDrive menu.

This installs slot. advance as the default power-on menu.
For EverDrive GBA Pro only; based on official firmware v26.1026.

1. Back up your saves. Copy the contents of SD_CARD to the SD-card root.
   Keep your existing USERNAME.TXT if you have already set a name.
2. In the EverDrive menu, select slot-advance-pro-test.efu, choose
   Install Firmware and follow the prompts.
3. After restarting, the cartridge should open slot. advance directly.

Put games in Games/GBA, Games/GB and Games/GBC.
Keep your existing edgba folder. A syscore folder on the SD card is not needed.
GB/GBC use the included Satoru v1.11 build with slot. hotkeys in
edgba/edapp/gb and edgba/edapp/gbc. Copy the edgba folder from this update too.
Borders default to off, with black around the game.
Keep Tilt off in the original EverDrive menu:
upstream Pro Tilt support is not ready; slot. also disables it at GB/GBC launch.
Artwork uses the same format as the EZ-Flash version. Copy your complete
SYSTEM/SLOT folder, including CARTS and CARTS_FLAT; LABELS alone is not enough.
Keep ROM filenames unchanged so they match the artwork. The included Label
Converter can prepare artwork from Cart Studio labels.

Left/Right chooses a game. L/R changes shelf. A plays. Start opens Settings.
Select adds/removes a favourite. Favourites from all three systems share an
alphabetical shelf, shown when nonempty. Your last shelf is remembered.
Settings includes the original EverDrive menu for cartridge settings/clock,
plus Thin/Chunky font and game titles below the cartridges. Chunky is the
default; an existing saved font choice is kept.
Hold Select for 3 seconds to save/return and eject. Start+Select opens the
in-game menu: the stock EverDrive menu for GBA, Satoru's menu for GB/GBC.
Change either shortcut in Settings > In-game hotkeys (A or Left/Right).
Settings save immediately. Hold-to-return can also be disabled.
GBA shortcuts require the stock EverDrive in-game-menu support for that ROM;
games without its IRQ patches cannot use either shortcut.
The original EverDrive loader still handles GBA saves, patches and game options.

This is a local experimental firmware build. Software/emulator checks pass;
physical installation, saving and return/eject transitions still need testing.

Restore
Copy RESTORE/edgba-pro-fw-v26.1026.efu to the SD-card root as restore.efu.
Its presence opens the original EverDrive menu at startup. Select restore.efu
and choose Install Firmware to restore stock firmware. We never install it
automatically. Remove restore.efu to boot slot. again if you did not restore.
If the menu cannot boot, copy that official file to the SD-card root as
recovery.efu and boot the cartridge to use its normal recovery process.
Remove recovery.efu after recovery completes.

Credits
Art/design by Brandon Kowalski and Markus.
GBA port by frankiet19, built on DS Style.
Optional Unscii 8 font by viznut, public domain; also used by EverFront.
EverDrive hardware library by Igor Golubovskiy (Krikzz), MIT licence.
Firmware-access research informed by EverFront by Nelynes.
GB/GBC emulator: Satoru by Excalica and its credited Goomba-family authors.
Release/source: https://github.com/Excalica/Satoru/releases/tag/v1.11
Its licences/permissions are retained in edgba/edapp/SATORU-*.txt.
Only the menu entry in the firmware package is modified; all other firmware
components, including MCU and FPGA images, match the official package.

EverDrive SDK licence:
Copyright (c) 2026 krikzz

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
