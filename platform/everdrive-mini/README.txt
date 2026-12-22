slot. advance @VERSION@ - EverDrive GBA Mini TEST

This is an experimental test build. It has not been tested on a physical GBA Mini.
Back up your complete SD card, including GBASYS and your saves, before testing.

INSTALLATION

1. Open the SD card on your computer. Inside GBASYS, rename the original
   GBAOS.gba file to STOCK.GBA. Keep it there so Settings > EverDrive menu
   can open the original menu. Do not rename slot. advance's boot file.
   If updating slot. advance, keep your existing STOCK.GBA and skip this rename.
2. Copy everything inside SD_CARD to the top level of your SD card.
   Merge the folders when asked. Keep the other files already in GBASYS.
   If updating, keep your existing saves and USERNAME.TXT.
3. Put your games in Games/GBA, Games/GB and Games/GBC.
4. Safely eject the card and turn on the GBA. It should open slot. advance.

To uninstall, delete GBASYS/GBAOS.gba and rename STOCK.GBA back to GBAOS.gba.
This installation does not flash cartridge firmware.
Use a FAT32 SD card, as you would for the original Mini menu.

ARTWORK AND THEMES

Open https://studio.slot-cfw.fyi/ and select the top level of your SD card.
Let Cart Studio scan your games, choose your labels and cartridge colours,
then click Write to card. Leave the card connected when it finishes.
Open Label Converter.exe, click Select SD card, select the same card and
click Convert labels and shells. Wait for Done before safely ejecting it.
Existing slot. advance artwork in SYSTEM/SLOT works without conversion.

Open THEME_STUDIO/Theme Studio.exe to create a background and slot colour.
Choose EverDrive GBA Mini, save it to the SD card, then select
Settings > Appearance > Custom on the GBA. Existing themes also work.

CONTROLS

Left and Right choose a game. L and R switch shelves. A launches a game.
Start opens Settings. Select adds or removes a favourite. B opens the
selected GBA game's save type and RTC options. B also returns from menus.
You can change the font, title text, clock, sounds and cartridge style in Settings.
Write your name in USERNAME.TXT if you want it displayed beside the clock.

GB and GBC games use Jagoomba Color. Press L+R for its menu. Turn the GBA
off and on to return to the shelves. GBA games do not have the Pro's
in-game menu, save states or hold-to-return shortcut on this cartridge.

SAVES

The Mini backs up the previous game's cartridge save when the menu starts.
GBA saves use GBASYS/save (.srm, .eep or .fla); GB/GBC saves use
GBASYS/emusave (.srm). These are the Mini's native locations, not the
EverDrive Pro or EZ-FLASH save folders. Transfer saves manually and keep
backups. Emulator saves may need conversion between emulator formats.

If a save cannot be recovered, the menu blocks another game from launching.
Do not delete pending-save records to bypass an error; keep your backup and
report the error before continuing.

slot. advance uses slot.'s design and DS Style's framework. The Mini's
cartridge and save routines are adapted from Warp Drive by Sergio Ayala.
Jagoomba Color is by EvilJagaGenius, based on Goomba Color by Dwedit
and Goomba by FluBBa.
