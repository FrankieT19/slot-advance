# slot. advance

slot. advance is a port of [slot.](https://github.com/slot-cfw/slot) for the Game Boy Advance, using [DS Style](https://github.com/FrankieT19/omega-de-ds-style-kernel) as its underlying framework.

Cartridge carousels for GBA, GB and GBC, with label artwork, cartridge colours, and Wood, Dark and Light themes. Supports EZ-FLASH Omega, the original Omega Definitive Edition, and EverDrive GBA Pro.

## Install

Download the ZIP for your cartridge from the [v1.3 release](https://github.com/FrankieT19/slot-advance/releases/tag/v1.3).

| Cartridge | Download |
| --- | --- |
| EZ-FLASH Omega | [Omega ZIP](https://github.com/FrankieT19/slot-advance/releases/download/v1.3/slot-advance-v1.3-omega.zip) |
| Original Omega DE, Rev A / Rev B | [Omega DE ZIP](https://github.com/FrankieT19/slot-advance/releases/download/v1.3/slot-advance-v1.3-omega-de.zip) |
| EverDrive GBA Pro | [EverDrive Pro ZIP](https://github.com/FrankieT19/slot-advance/releases/download/v1.3/slot-advance-v1.3-everdrive-pro.zip) |

The newer DE B / EZODE-B and EverDrive GBA Mini / X5 are not supported.

1. Back up your SD card and saves.
2. Copy the **contents of `SD_CARD`** to the root of your card, merging folders. When updating, keep your saves and `USERNAME.TXT`.
3. Put games in `Games/GBA`, `Games/GB` and `Games/GBC`.
4. Install the update for your cartridge:
   - **Omega / Omega DE:** hold **R** while powering on and follow the updater. Keep the filename `ezkernel.bin` for Omega or `ezkernelnew.bin` for Omega DE.
   - **EverDrive Pro:** select `slot-advance-pro.efu` in the original EverDrive menu and choose **Install Firmware**. From slot. advance, open **Settings → EverDrive menu** first. Keep your existing `edgba` folder and merge the supplied files into it. Copy both the EFU and `SLOTADV/FRONTEND.BIN` when updating.

Restart the GBA to open slot. advance. The EverDrive ZIP includes stock firmware and restore instructions in its README.

## Artwork

Use [slot. Cart Studio](https://studio.slot-cfw.fyi/) to find labels and choose cartridge colours. Select your SD-card root, choose your artwork, then use its **slot. advance** export to write `SYSTEM/SLOT`.

**Fallback:** if that export is not offered, download the labels and open **Label Converter.exe**. Select your card and click **Convert labels and shells**. Keep the card connected until you have finished converting.

Both cartridge families use the same `SYSTEM/SLOT` artwork. Copy the whole folder, including `CARTS` and `CARTS_FLAT`, and keep ROM filenames unchanged.

## Controls

| Button | Action |
| --- | --- |
| Left / Right | Choose a game; hold to scroll |
| L / R | Change shelf |
| A | Play |
| Start | Settings |
| B | Back in menus; GBA boot options on Omega's shelf |
| Select | Toggle favourite on EverDrive Pro |

By default, **Start + Select** opens the in-game menu. Hold **Select for three seconds** to return to the shelf and eject. Change the shortcuts under **Settings → In-game hotkeys**. On Omega, GBA shortcuts use Addon mode. On EverDrive Pro, they require the game's native in-game-menu support; the original EverDrive menu is retained.

GB/GBC borders start off. Set **Show clock** to **Off** to hide the clock. Edit the first line of `USERNAME.TXT` to show a name in the footer, up to 10 characters.

**Omega:** use **Set date and time** and **Cartridge settings** for the clock and EZ-FLASH options. **EverDrive Pro:** use **EverDrive menu** for the clock and cartridge options. B on the Pro shelf does nothing; the original menu is reached through Settings.

EverDrive Pro also offers an alphabetical favourites shelf, **Thin / Chunky** fonts and optional game titles. The Omega builds retain their existing carousel and font.

## Moving between cartridges

`Games`, `SYSTEM/SLOT` and `USERNAME.TXT` can be copied between cards. Saves keep each cartridge's native folders and formats, so transferring progress is manual. See [moving games, artwork and saves](docs/MOVING_CARDS.md).

## Showcase and discussion

[Watch the v1.0 showcase](https://www.youtube.com/watch?v=XQxO3N3EVzI). Later versions add return-to-shelf ejection, rebindable in-game shortcuts and a clock toggle; v1.3 adds EverDrive Pro support.

[Discuss slot. advance on GBAtemp](https://gbatemp.net/threads/slot-advance-a-modern-frontend-for-the-game-boy-advance.686336/).

## Credits

slot. design by [Brandon Kowalski and contributors](https://github.com/slot-cfw/slot), with cartridge artwork by [Markus](https://github.com/MarkusMaribu). GBA port and DS Style by [frankiet19](https://github.com/FrankieT19), built on the EZ-FLASH kernels and SimpleLight.

The EverDrive port uses Krikzz's native loader and in-game menu, with hardware research informed by [EverFront](https://github.com/nelynes/everfront). GB/GBC use a modified [Satoru](https://github.com/Excalica/Satoru) build on Pro and Jagoomba on Omega. The optional Chunky font is [Unscii](https://github.com/viznut/unscii) by viznut.

[Build instructions](docs/BUILD.md) · [Cartridge comparison](docs/CARTRIDGE_PARITY.md) · [Licence](LICENSE) · [Notices](NOTICE.md)
