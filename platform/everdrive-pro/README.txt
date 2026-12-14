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
GB/GBC use the emulators in edgba/edapp/gb and edgba/edapp/gbc.
Artwork uses the same format as the EZ-Flash version. Copy your complete
SYSTEM/SLOT folder, including CARTS and CARTS_FLAT; LABELS alone is not enough.
Keep ROM filenames unchanged so they match the artwork. The included Label
Converter can prepare artwork from Cart Studio labels.

Left/Right chooses a game. L/R changes shelf. A plays. Start opens Settings.
Select opens the original EverDrive menu for cartridge settings and the clock.
The default EverDrive in-game menu is retained, with its configured hotkey
(L+R by default). The original loader handles saves, patches and game options.
Omega's Hold Select shortcut and custom in-game menu are not used here.

This is a local experimental firmware build. Software/emulator checks pass;
physical installation, saving and return/eject transitions still need testing.

Restore
Copy RESTORE/edgba-pro-fw-v26.1026.efu to the SD card. Open the original
EverDrive menu with Select and install that file to restore stock firmware.
If the menu cannot boot, copy that official file to the SD-card root as
recovery.efu and boot the cartridge to use its normal recovery process.
Remove recovery.efu after recovery completes.

Credits
Art/design by Brandon Kowalski and Markus.
GBA port by frankiet19, built on slot. advance/DS Style.
EverDrive hardware library by Igor Golubovskiy (Krikzz), MIT licence.
Firmware-access research informed by EverFront by Nelynes.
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
