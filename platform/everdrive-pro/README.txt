slot. advance v1.3 - EverDrive GBA Pro

INSTALL
1. Back up your SD card and saves.
2. Copy the contents of SD_CARD to the root of your card, merging folders.
3. Put games in Games/GBA, Games/GB and Games/GBC.
4. Open Settings > EverDrive menu, select slot-advance-pro.efu and choose
   Install Firmware. On a stock cartridge, select the EFU in its normal menu.
5. Restart the GBA. slot. advance is now the default menu.
Keep your existing edgba folder and merge the supplied files into it.
Copy both the EFU and SLOTADV/FRONTEND.BIN when updating.
When updating, keep your existing saves and USERNAME.TXT.

ARTWORK
Use slot. Cart Studio to find labels and choose cartridge colours:
https://studio.slot-cfw.fyi/
Use its slot. advance export to put the artwork in SYSTEM/SLOT.
If that export is not available, download the labels and use the included
Label Converter.exe: select your card, then Convert labels and shells.
Keep the card connected until you have finished converting.
Artwork and ROM folders are shared by all three cartridge versions.

YOUR NAME
Edit USERNAME.TXT on the card. Its first line displays up to 10 characters.
Leave it empty for a blank footer.

CONTROLS
Left/Right: choose a game; hold to scroll. L/R: change shelf.
A: play. Start: settings. Settings > Help lists the controls.
Start+Select opens the in-game menu. Hold Select for 3 seconds to return
and eject. Change the shortcuts in Settings > In-game hotkeys.
Show clock can be turned off in Settings. GB/GBC borders start off.
Set the clock and cartridge options through Settings > EverDrive menu.
Select toggles a favourite. Font and Show titles are also in Settings.
B goes back in menus; it has no action on the shelf.
GBA in-game shortcuts need native EverDrive in-game-menu support for that ROM.

MOVING BETWEEN CARTRIDGES
Saves stay in edgba/gamedata, in the EverDrive native format.
Save transfers are manual. Keep the native save folders; copying ROMs and
artwork alone does not transfer progress. Instructions:
https://github.com/FrankieT19/slot-advance/blob/main/docs/MOVING_CARDS.md

RESTORE
To return to stock firmware, copy RESTORE/edgba-pro-fw-v26.1026.efu to the
card root as restore.efu. Restart, select it in the original EverDrive menu
and choose Install Firmware. If the menu cannot boot, use recovery.efu as
the filename instead, then start the cartridge. Remove the recovery file
afterwards. Based on official Pro firmware v26.1026.

Source, credits and licences: https://github.com/FrankieT19/slot-advance
