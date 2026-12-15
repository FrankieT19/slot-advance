# Cartridge comparison for v1.3

This compares the published Omega v1.2.4 feature set with the Pro port. The v1.3 Omega builds change the displayed version; their existing frontend and loader behaviour are retained.

## Shared frontend and library

| Feature | Omega / Omega DE | EverDrive Pro |
| --- | --- | --- |
| GBA, GB and GBC carousels; skip empty shelves | Yes | Yes |
| Cartridge labels, shell colours, realistic/simple design | Same converted artwork | Same converted artwork |
| Wood, Dark and Light themes; UI sounds | Yes | Yes |
| Insert and powered-return eject animations/sound | Yes | Yes |
| ROM folders | `Games/GBA`, `Games/GB`, `Games/GBC` | Same |
| Artwork folder | `SYSTEM/SLOT`, including `CARTS` and `CARTS_FLAT` | Same |
| Footer name and optional clock | Root `USERNAME.TXT`, 10 characters | Same |
| Remember last system shelf and position | Yes | Yes, including favourites |
| Hold Select to return; Start+Select for menu; rebinding | GBA Addon, GB/GBC | GBA with native IRQ patches, GB/GBC |
| GB/GBC border behaviour | Borders disabled | Off at boot; manual session opt-in |
| Settings navigation | A enters, B returns | Same |
| Files per system shelf | 512 | 512 |
| Favourites shelf | No; earlier prototype was withdrawn for browsing lag | Alphabetical mixed shelf; up to the scanned 1,536 games |
| Font and title choices | Original DS Style font, hidden titles | Thin/Chunky and Show titles |

The core Omega features are present on Pro, with native equivalents for cartridge settings. The frontends are not identical: favourites, font selection and titles remain Pro additions. Backporting those to Omega is separate work; this release does not restore the withdrawn favourites prototype.

## Cartridge-specific functions

| Function | Omega / Omega DE | EverDrive Pro |
| --- | --- | --- |
| GBA loader and in-game menu | EZ-FLASH Addon engine, slot. menu styling | Original Krikzz loader and in-game menu |
| Save states and cheats | EZ-FLASH Addon settings/files | Native EverDrive settings/files; native game compatibility applies |
| Cartridge clock | Settings → Set date and time | Settings → EverDrive menu → Options → RTC Setup |
| Hardware settings | RTC, backups, patch engine, intro; DE Mode B/LED | Native options, save types, clock and sensors through EverDrive menu |
| B on the shelf | GBA boot options | No action; stock browser only through Settings |
| GB/GBC emulator | Modified Jagoomba Color v0.5 | Modified Satoru v1.11 EverDrive build |
| Return transition | GBA Addon and emulator fade through black | Native GBA exit through black; emulator fades; both replay eject |
| Firmware update | R at power-on; `ezkernel.bin` / `ezkernelnew.bin` | Install `slot-advance-pro.efu`; frontend in `SLOTADV/FRONTEND.BIN` |

Pro Tilt stays disabled for GB/GBC launches following Satoru's upstream save-corruption warning. Native GBA sensor settings are preserved. Safe boot, game-specific save types and other native Pro controls are available through its original menu in Settings.

## Portability

ROMs, artwork and the username file can move between cards without conversion. Both frontends use the same BMP validation, cartridge dimensions, artwork paths and navigation timing. GB/GBC game compatibility can differ between emulator versions.

Native save paths, emulator containers, states, RTC data and settings are cartridge-specific. They are deliberately not redirected or automatically synchronised. See [manual save transfers](MOVING_CARDS.md).

## Release checks

The preparation checks compile all three targets, enforce kernel/firmware/RAM budgets, exercise both frontends with the same converter output, and verify the package filenames, empty username files, converter hashes and lack of bundled user games/saves. Pro checks also cover IRQ/menu return paths, hotkey rebinding, repeated emulator resumes, saves, black margins and firmware component preservation.

The v1.3 preparation passed 2,729 Omega frontend checks and 5,582 Pro frontend checks, plus the boot-header, Pro payload and firmware-container checks. All three ZIPs passed independent file-list, hash and archive-integrity checks.

Software checks do not replace a cartridge test. Before publishing Pro, confirm the latest GBA menu can reopen, hold-return/eject works, GB/GBC resume normally, and a normal battery save survives returning, changing games and restarting. Hardware confirmation and cross-cartridge save-transfer tests are still pending.
