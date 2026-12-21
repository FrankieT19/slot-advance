# Custom backgrounds

Theme Studio prepares a custom background and slot colour for EZ-FLASH Omega,
the original Omega DE (Rev A/B), and EverDrive GBA Pro. It is one Windows EXE;
no Python, compiler or internet connection is needed.

1. Open Theme Studio and click **Choose image**. PNG, JPEG, WebP and BMP work.
2. Leave **Keep image proportions** on for a centred crop, or turn it off to
   stretch the whole image across the screen. The app resizes it automatically.
3. Choose a black, white or custom slot colour. Use the **Skeuomorphic** checkbox
   to preview either cartridge and slot style. The two styles share the tint.
4. Select your cartridge and the top level of its SD card. Click **Save to SD card**.
5. The first time, leave **Include the firmware update** checked. Safely eject
   the card and install that update:
   - **Omega / Omega DE:** start the GBA holding R and follow the update instructions.
   - **EverDrive Pro:** open Settings → EverDrive menu, select
     `slot-advance-pro.efu`, choose Install Firmware, and restart after it finishes.
6. In slot. advance, open Settings and change **Appearance** to **Custom**.

For later background changes, uncheck **Include the firmware update**, save the
theme and restart the GBA. The file is the same for all three cartridges, so
`SYSTEM/SLOT/THEME.BIN` can also be copied between cards. Your games, saves,
settings, username and cartridge artwork are kept in place.

The font, titles and Home/Settings controls in the preview let you check those
views; they do not change your cartridge's settings. Font and Show titles are
available in the firmware's Settings on all three cartridges.

## Implementation and checks

The v1.4 loader reads one fixed-format file during startup, before displaying
the shelf. It verifies its dimensions, length, reserved fields, native colours
and CRC, then keeps its background and four slot layers in reserved PSRAM.
An absent, truncated, damaged or unsupported file falls back to Wood and leaves
Custom out of the appearance cycle. There is no filesystem access or image
conversion during drawing. The artwork cache retains its previous capacity.

The file is 113,320 bytes: a 40-byte little-endian header and 113,280 bytes of
native GBA RGB555 pixels. The header is `8sHHI8HII`: `SLTTHM1\0`, width 240,
height 160, payload length, eight UI colours, CRC-32 and zero reserved flags.
The CRC covers the first 32 header bytes followed by the payload. The palette
is footer ink, body ink, panel background, panel ink, selection background,
selection ink, shadow and chosen tint. The payload is a 240×160 background,
then 240×19 realistic back/front and flat back/front layers. Only the layers
use `0x8000` as a transparent pixel. Pixel data uses GBA channel order, not BMP
channel order.

Omega reserves page-zero PSRAM `0x08FB0000..0x08FCBA80`, below its existing
artwork cache. Pro reserves `0x08740000..0x0875BA80`, between its artwork cache
and file table. Compile-time assertions check these boundaries. No full-screen
buffer is added to EWRAM.

The Windows preview DLLs compile the actual `slot_render.h` and shelf renderer.
A GBA fixture checks all 38,400 RGB555 pixels against them in mGBA across both
backends, fonts, cartridge styles, title visibility and Home/Settings screens.
Filesystem integration tests cover configuration persistence, failed reads,
corruption, incremental redraw and the absence of SD reads during drawing.
Physical-cartridge performance and installation still require hardware tests.

## Build the standalone application

Build the Omega kernels and Pro package first, using the commands in BUILD.md.
Then, with Python/Pillow and TinyCC installed:

```powershell
python tools/fetch_theme_examples.py
python tools/build_theme_resources.py --tcc path/to/tcc
python tests/test_theme_model.py
python tools/test_theme_preview.py --core path/to/mgba_libretro.dll
python tools/build_theme_app.py --pro-package path/to/pro-package --bundler-path path/to/PyInstaller --tcl-library path/to/tcl8.6
```

The first command downloads only the three pinned preview labels. The resulting
EXE embeds the converted example carts, both native preview libraries, and the
ready-built firmware files. It does not bundle a compiler or source checkout.
Build caches and example scans stay outside Git.
