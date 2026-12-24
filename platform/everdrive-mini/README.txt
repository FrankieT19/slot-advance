slot. advance @VERSION@ - corrected EverDrive GBA Mini TEST

This fixes the Mini integration in the first test build, using compatibility
work from Amoleo-OS. It keeps slot. advance's existing frontend and features.
It has passed software tests but still needs a physical Mini test.

INSTALLATION

1. Back up your SD card and saves. Use a FAT32 card with the Mini's original
   GBASYS system folders already installed. Keep those folders and files.
2. Copy everything inside SD_CARD to the top level of your card. Merge the
   folders and replace the supplied program files. Keep your existing saves
   and USERNAME.TXT. Do not rename GBAOS.gba to STOCK.GBA for this build.
3. Put GBA games in Games/GBA, GB games in Games/GB and GBC games in Games/GBC.
4. Safely eject the card and turn on the GBA. It should open slot. advance.

If you installed the earlier Mini test, replace all supplied SD_CARD files,
including GBASYS/GBAOS.gba and SLOTADV/MINI.BIN. Your old STOCK.GBA backup can
stay in place, but this corrected build does not need it.

This uses the original Mini OS 1.16 for cartridge startup, launching and save
handling. It does not flash firmware. Hold B while powering on for the original
menu if the frontend cannot load. You can also open it through Settings.

To uninstall, restore your original GBASYS/GBAOS.gba backup. If needed, the
RESTORE folder contains an unmodified Mini OS 1.16: copy its GBASYS folder
to the top level of your card and replace GBAOS.gba.

ARTWORK AND THEMES

Open https://studio.slot-cfw.fyi/ and select the top level of your SD card.
Choose your game labels and cartridge colours, then click Write to card.
Leave the card connected. Open Label Converter.exe, select the same card
and click Convert labels and shells. Wait for Done before safely ejecting it.
Existing artwork in SYSTEM/SLOT works without conversion.

Open THEME_STUDIO/Theme Studio.exe to create a background and slot colour.
Choose EverDrive GBA Mini, save it to your card, then choose
Settings > Appearance > Custom on the GBA. Existing custom themes still work.

CONTROLS

Left and Right choose a game. L and R change shelves. A launches a game.
Start opens Settings. Select adds or removes a favourite. B opens a GBA
game's save type and RTC options. B returns from menus.
The font, titles, clock, sounds, animations and cartridge style are in Settings.
Write your name in USERNAME.TXT if you want it beside the clock.

GB/GBC use Jagoomba Color with borders disabled. L+R opens its menu.
Power off and on to return to the shelves. Mini has no GBA in-game menu,
save states or hold-to-return shortcut.

SAVES

The original Mini OS backs up the previous game's cartridge save at startup,
before slot. advance opens. Let it finish before removing the card.
GBA saves stay in GBASYS/save (.srm, .eep or .fla). GB/GBC saves stay in
GBASYS/emusave (.srm). Save transfers between cartridge types are manual;
emulator containers may need conversion. Keep your backups while testing.

slot. design by Brandon Kowalski and contributors; cartridge artwork by Markus.
slot. advance and DS Style by frankiet19. Mini compatibility work adapted from
ValadAmoleo's Amoleo-OS, with Krikzz's Mini SDK and original menu.
RTC routines adapted from Warp Drive by Sergio Ayala.
Jagoomba Color by EvilJagaGenius, based on Goomba Color by Dwedit and Goomba
by FluBBa. Source and notices: https://github.com/FrankieT19/slot-advance
