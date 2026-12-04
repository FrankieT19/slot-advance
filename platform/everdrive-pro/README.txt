slot. advance - EverDrive GBA Pro local test

Requires official Pro firmware v26.1026. Check Device Info in the EverDrive menu.

1. Back up your saves, extract this ZIP on your PC and connect the SD card.
2. Run Install.bat, enter the SD-card drive letter, then choose Install.
3. Put games in Games/GBA, Games/GB and Games/GBC.
4. Safely eject the card and boot the EverDrive.

Use existing slot. advance artwork in SYSTEM/SLOT and USERNAME.TXT at the root.
The included Label Converter produces the same artwork format.
GB/GBC games use the emulators installed in edgba/edapp/gb and edgba/edapp/gbc.
Install those through the usual EverDrive setup before testing these shelves.

Left/Right chooses a game. L/R changes shelf. A launches. Start opens Settings.
Select opens the original EverDrive menu for cartridge options and diagnostics.
Games use the original EverDrive loader, game configuration and save paths.
Use the stock in-game menu's Exit Game to return. Its normal hotkey applies.
The native EverDrive in-game menu is retained.
Hold-Select exit and the Omega in-game menu are not used on this test port.
Set the clock and cartridge options in the original EverDrive menu.
Power-cycle to return to slot. after using the original file browser.

To restore the original menu, run Install.bat and choose Restore.
The installer keeps a verified original menu backup inside SLOTADV.
This installs an SD-card menu patch. Cartridge firmware is not reflashed.

This is an experimental local port, awaiting testing on a real GBA Pro.
Its firmware bridge and memory layout have been inspected and built, and
software checks exercise the frontend and installer. Launch, save recovery
and warm-return behavior must be verified on the cartridge.

Art/design by Brandon Kowalski and Markus.
GBA port by frankiet19, using slot. advance/DS Style rendering and navigation.
EverDrive hardware library by Igor Golubovskiy (Krikzz), MIT licence.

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
