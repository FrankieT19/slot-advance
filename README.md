# slot. advance

slot. advance is a port of [slot.](https://github.com/slot-cfw/slot) for the Game Boy Advance, using [DS Style](https://github.com/FrankieT19/omega-de-ds-style-kernel) as its underlying framework.

Cartridge carousels for GBA, GB and GBC, with label artwork, cartridge colours, and Wood, Dark, Light and custom themes. Supports EZ-FLASH Omega, the original Omega Definitive Edition, and EverDrive GBA Pro.

## Install

Download the ZIP for your cartridge below. Version v1.4.1 is available for the three supported cartridges. An experimental Mini test build is also included.

| Cartridge | Download |
| --- | --- |
| EZ-FLASH Omega | [Omega ZIP](https://github.com/FrankieT19/slot-advance/releases/download/v1.4.1/slot-advance-v1.4.1-omega.zip) |
| Original Omega DE, Rev A / Rev B | [Omega DE ZIP](https://github.com/FrankieT19/slot-advance/releases/download/v1.4.1/slot-advance-v1.4.1-omega-de.zip) |
| EverDrive GBA Pro | [EverDrive Pro ZIP](https://github.com/FrankieT19/slot-advance/releases/download/v1.4.1/slot-advance-v1.4.1-everdrive-pro.zip) |
| EverDrive GBA Mini — **TEST** | [Mini TEST ZIP](https://github.com/FrankieT19/slot-advance/releases/download/v1.4.1/slot-advance-v1.4.1-everdrive-mini-TEST.zip) |

The newer DE B / EZODE-B is not supported. The Mini build has passed software checks but has not been tested on a physical cartridge. Back up your complete card and saves before trying it. Older EverDrive GBA X5 models have not been tested.

**Mini users:** follow the separate Mini steps below instead. The following steps apply to Omega, Omega DE and Pro.

1. Extract the ZIP on your computer and back up your SD card and saves.
2. Open the extracted **`SD_CARD`** folder. Copy everything inside it to the **top level of your SD card**, rather than copying the `SD_CARD` folder itself. The top level is the first folder you see when opening the card, such as `D:\` on Windows. Add the supplied files to any existing folders. If you are updating, keep your saves and `USERNAME.TXT`, and replace the other supplied program files.
3. Copy your GBA games into `Games/GBA`, GB games into `Games/GB`, and GBC games into `Games/GBC` on the card. These folders are included in the download.
4. Follow the installation steps below for your cartridge.

### EZ-FLASH Omega / Omega DE

1. Safely eject the card from your computer and put it back into the EZ-FLASH.
2. Turn on the GBA while holding **R**, then follow the on-screen instructions to update the kernel. Keep the supplied filename: `ezkernel.bin` for Omega or `ezkernelnew.bin` for Omega DE.
3. Once the update has finished, restart the GBA to open slot. advance.

### EverDrive GBA Pro

Keep your existing `edgba` folder on the card and add the supplied files to it. Do not delete that folder.

1. Safely eject the card from your computer, put it back into the EverDrive and turn on the GBA.
2. In the EverDrive's original file browser, open the top level of the card and select **`slot-advance-pro.efu`**. Choose **Install Firmware** and follow the on-screen instructions. If slot. advance is already installed, press **Start** and choose **EverDrive menu** to reach that file browser first.
3. Once the update has finished, restart the GBA. It will now open slot. advance automatically.

For future updates, copy all the supplied `SD_CARD` contents again before installing `slot-advance-pro.efu`. The update needs both that file and `SLOTADV/FRONTEND.BIN`. The ZIP's README also explains how to restore the original EverDrive firmware.

### EverDrive GBA Mini — corrected local test

The first v1.4.1 Mini test is reported broken. The corrected build on this branch uses Mini compatibility work from Amoleo-OS while retaining our frontend and features. It is being tested locally; the published Mini download above has not been replaced yet.

1. Back up your card and saves. Use a FAT32 card with the original Mini system folders installed.
2. Copy the corrected test's `SD_CARD` contents to the top level of the card, merging folders and replacing the supplied program files. Keep your saves and `USERNAME.TXT`. Replace both `GBASYS/GBAOS.gba` and `SLOTADV/MINI.BIN`; do not rename the boot file to `STOCK.GBA`.
3. Safely eject the card and turn on the GBA. It should open slot. advance directly. No firmware flashing is needed.

Hold **B** at power-on for the original Mini menu if the frontend cannot load. It is also available through Settings. To uninstall, restore your original `GBASYS/GBAOS.gba` backup, or use the unmodified Mini OS 1.16 file supplied in `RESTORE`.

Font/title options, favourites, artwork, custom themes and per-game save/RTC options are retained. Jagoomba supplies GB/GBC, with **L+R** for its menu. Power off and on to return to the shelves. Mini has no GBA in-game menu, save states or hold-to-return.

## Artwork

Add your games to the card before using [slot. Cart Studio](https://studio.slot-cfw.fyi/). It finds label artwork and lets you choose cartridge colours.

### EverDrive GBA Pro / Mini

Use Cart Studio to get the labels, then use the included Windows converter to prepare them for slot. advance:

1. Connect your SD card to your computer and open [Cart Studio](https://studio.slot-cfw.fyi/).
2. Select the card's top-level folder in Cart Studio. Let it scan your games, then choose the labels and cartridge colours you want.
3. Click **Write to card** and wait for it to finish. Leave the card connected; you do not need to eject it when Cart Studio tells you to.
4. Open **Label Converter.exe** from the extracted slot. advance download. Click **Select SD card...** and select the same top-level folder.
5. Click **Convert labels and shells** and wait for the **Done** message. The converter creates the cartridge artwork in `SYSTEM/SLOT` on your card.
6. Safely eject the card, put it back into the EverDrive and turn on the GBA.

If Cart Studio downloads `labels.zip` instead of writing to the card, extract it and copy its **`Labels`** folder to the top level of the card before running Label Converter.

### EZ-FLASH Omega / Omega DE

1. Connect your SD card to your computer and open [Cart Studio](https://studio.slot-cfw.fyi/).
2. Select the card's top-level folder. Let it scan your games, then choose the labels and cartridge colours you want.
3. Click **Write to card** and wait for it to finish. Cart Studio recognises `ezkernel.bin` or `ezkernelnew.bin` on your card and automatically creates the artwork in `SYSTEM/SLOT`. You do not need Label Converter.
4. Safely eject the card, put it back into the EZ-FLASH and turn on the GBA.

If Cart Studio offers **Download for slot. advance** instead, download and extract the ZIP, then copy its contents to the top level of your card, adding the files to the existing folders.

**Converter fallback:** if Cart Studio only supplies ordinary labels, make sure its `Labels` folder is on your card. Open **Label Converter.exe**, click **Select SD card...**, select the card's top-level folder, then click **Convert labels and shells**. Wait for **Done** before safely ejecting the card. You do not need to eject it between using Cart Studio and running the converter.

All cartridge versions use the same converted artwork. To reuse it on another card, copy the whole `SYSTEM/SLOT` folder and keep the ROM filenames unchanged.

## Custom backgrounds

The Windows **Theme Studio** is included in every download. Install slot. advance v1.4 or later first, then:

1. Open the extracted **THEME_STUDIO** folder and run **Theme Studio.exe**.
2. Click **Choose image** and select your background. Leave **Keep image proportions** on for a centred crop, or turn it off to stretch the whole image across the screen.
3. Choose a black, white or custom slot colour. Use the preview to check both cartridge styles and the Home and Settings screens.
4. Select your cartridge, click **Select SD card...** and choose the card's top-level folder. Click **Save to SD card** and wait for confirmation.
5. Safely eject the card and restart the GBA. Open Settings and change **Appearance** to **Custom**.

Theme Studio resizes the image and saves `SYSTEM/SLOT/THEME.BIN`. It does not install firmware. To change your background later, save a new theme and restart the GBA. The same theme file works on every cartridge version.

## Controls

| Button | Action |
| --- | --- |
| Left / Right | Choose a game; hold to scroll |
| L / R | Change shelf |
| A | Play |
| Start | Settings |
| B | GBA game options; back in menus |
| Select | Toggle favourite on EverDrive Pro / Mini |

In Settings, press **Up / Down** to choose an item, **A** to open or change it, and **B** to return to the previous menu.

On Omega and Pro, **Start + Select** opens the in-game menu. Hold **Select for three seconds** to return to the shelf with the eject animation. To change the shortcuts, open Settings and choose **In-game hotkeys**. On Omega, set **Boot mode** to **Addons** in Settings to use the GBA shortcuts; this is the default. On EverDrive Pro, the GBA shortcuts work in games supported by its original in-game menu.

On Omega and Pro, press **B** on a GBA game to change its **In-game features** or **Save type**. Press **A** or **Left / Right** to change a choice, and **B** to close. Choices are remembered for that game and save immediately. **Default** follows your usual boot mode. **Off** uses Clean boot on Omega or Safe boot on EverDrive, disabling that game's in-game features. Leave **Save type** on **Auto** unless a game needs a specific type. On Mini, this popup offers **Save type** and **In-game RTC** instead.

GB/GBC borders are disabled by default. To hide the clock, open Settings and set **Show clock** to **Off**. To add your name to the footer, open `USERNAME.TXT` at the top level of the card in a text editor, enter your name on the first line and save the file. slot. advance displays up to 10 characters. Leave the file empty if you do not want a name.

**Omega:** use **Set date and time** and **Cartridge settings** for the clock and EZ-FLASH options. **EverDrive Pro:** use **EverDrive menu** for the clock and cartridge options. **Mini test build:** use **Set date and time** for the clock. The original EverDrive menu is reached through Settings.

All versions offer **Thin / Chunky** fonts and optional game titles. EverDrive Pro and the Mini test build also offer an alphabetical favourites shelf.

## Moving between cartridges

`Games`, `SYSTEM/SLOT` and `USERNAME.TXT` can be copied between cards. Saves keep each cartridge's native folders and formats, so transferring progress is manual. See [moving games, artwork and saves](docs/MOVING_CARDS.md).

## Showcase and discussion

[Watch the v1.0 showcase](https://www.youtube.com/watch?v=XQxO3N3EVzI). Later versions add return-to-shelf ejection, rebindable in-game shortcuts and a clock toggle; v1.3 adds EverDrive Pro support.

[Discuss slot. advance on GBAtemp](https://gbatemp.net/threads/slot-advance-a-modern-frontend-for-the-game-boy-advance.686336/).

## Credits

slot. design by [Brandon Kowalski and contributors](https://github.com/slot-cfw/slot), with cartridge artwork by [Markus](https://github.com/MarkusMaribu). GBA port and DS Style by [frankiet19](https://github.com/FrankieT19), built on the EZ-FLASH kernels and SimpleLight.

The EverDrive Pro port uses Krikzz's native loader and in-game menu, with hardware research informed by [EverFront](https://github.com/nelynes/everfront). GB/GBC use a modified [Satoru](https://github.com/Excalica/Satoru) build on Pro and Jagoomba on Omega and Mini. The optional Chunky font is [Unscii](https://github.com/viznut/unscii) by viznut.

The experimental Mini backend adapts cartridge and save routines from [Warp Drive by Sergio Ayala](https://github.com/sergiosmartdesign/Warp-Drive).

[Build instructions](docs/BUILD.md) · [Cartridge comparison](docs/CARTRIDGE_PARITY.md) · [Licence](LICENSE) · [Notices](NOTICE.md)
