# Cartridge comparison for v1.4.1

All three builds share the custom-theme format, artwork folders, fonts and optional game titles. Cartridge loaders, save handling and hardware settings remain native to each cartridge.

## Shared frontend and library

| Feature | Omega / Omega DE | EverDrive Pro |
| --- | --- | --- |
| GBA, GB and GBC carousels; skip empty shelves | Yes | Yes |
| Cartridge labels, shell colours, realistic/simple design | Same converted artwork | Same converted artwork |
| Wood, Dark, Light and Custom themes; UI sounds | Yes | Yes |
| Theme Studio and shared `SYSTEM/SLOT/THEME.BIN` | Yes | Yes |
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
| Font and title choices | Thin/Chunky and Show titles; Thin default | Same choices; Chunky default |

Favourites remain Pro-only among the supported builds; the experimental Mini also includes them. This update adds font and title choices to Omega without restoring its withdrawn favourites prototype.

## Cartridge-specific functions

| Function | Omega / Omega DE | EverDrive Pro |
| --- | --- | --- |
| GBA loader and in-game menu | EZ-FLASH Addon engine, slot. menu styling | Original Krikzz loader and in-game menu |
| Save states and cheats | EZ-FLASH Addon settings/files | Native EverDrive settings/files; native game compatibility applies |
| Cartridge clock | Settings → Set date and time | Settings → EverDrive menu → Options → RTC Setup |
| Hardware settings | RTC, backups, patch engine, intro; DE Mode B/LED | Native options, save types, clock and sensors through EverDrive menu |
| B on the shelf | Per-game GBA in-game features and save type | Same popup, including GBA favourites |
| GB/GBC emulator | Modified Jagoomba Color v0.5 | Modified Satoru v1.11 EverDrive build |
| Return transition | GBA Addon and emulator fade through black | Native GBA exit through black; emulator fades; both replay eject |
| Firmware update | R at power-on; `ezkernel.bin` / `ezkernelnew.bin` | Install `slot-advance-pro.efu`; frontend in `SLOTADV/FRONTEND.BIN` |

Pro Tilt stays disabled for GB/GBC launches following Satoru's upstream save-corruption warning. Native GBA sensor settings are preserved. The game-options popup remembers Default/On/Off in-game features and save type per GBA game. Omega maps Off to Clean boot; Pro maps it to Safe boot. Other native Pro controls remain available through its original menu in Settings.

## Portability

ROMs, artwork and the username file can move between cards without conversion. Both frontends use the same BMP validation, cartridge dimensions, artwork paths, custom-theme format and navigation timing. GB/GBC game compatibility can differ between emulator versions.

Native save paths, emulator containers, states, RTC data and settings are cartridge-specific. They are deliberately not redirected or automatically synchronised. See [manual save transfers](MOVING_CARDS.md).

## Release checks

The preparation checks compile all three targets, enforce kernel/firmware/RAM budgets, exercise both frontends with the same converter output, and verify the package filenames, empty username files, converter hashes and lack of bundled user games/saves. Pro checks also cover IRQ/menu return paths, hotkey rebinding, repeated emulator resumes, saves, black margins and firmware component preservation.

The v1.4 audit covers custom-theme validation and fallback, exact preview/framebuffer comparisons, both fonts and title visibility, per-game options, interrupted settings writes and package contents. Fault-injection tests include partial copies, failed rollback and repeated retries; they verify that configuration recovery leaves game saves unchanged.

Software checks do not replace a cartridge test. The released v1.4 behaviour and earlier EverDrive IRQ/return fixes are retained. v1.4.1 updates the Omega NOR interrupt guard and the converter's macOS metadata filtering. Physical NOR timing still needs confirmation on a cartridge.

## EverDrive GBA Mini — TEST

The separate Mini test download shares fonts, titles, favourites, labels,
custom themes and Theme Studio with Pro. It boots from `GBASYS/GBAOS.gba`
and loads its frontend from `SLOTADV/MINI.BIN`; it does not use a Pro EFU.
It offers per-game save type/RTC settings and a clock editor, and keeps
native Mini save folders. GB/GBC use Jagoomba with borders disabled.
GBA in-game menus, states, hotkeys and powered-return ejection are absent.

Software and emulator checks pass, but the Mini has not been tested on a
physical cartridge. See [Mini implementation and test limits](EVERDRIVE_MINI.md).
