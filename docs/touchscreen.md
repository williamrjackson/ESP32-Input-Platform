# Touchscreen build (ES3C35P / Hosyond 3.5-inch)

This is an LVGL-equipped version of Input Studio with the same physical input/output and serial capabilities as the Super Mini build, plus on-screen simulation and status. Use GPIO43/44, GPIO45/46 or the onboard BOOT button with the required acknowledgement; MCP23017 expansion shares SDA38/SCL39 with touch. Display/audio/SD/USB/memory pins remain reserved. Built-in RGB uses GPIO40.

See [shared I/O profiles, migration, WS2812 and multi-position switch setup](io.md). Explicit Virtual mappings remain available for screen-only controls. Old virtual-only touchscreen configurations are migrated safely rather than activating old display-pin assignments.

## Supported board and verification

Target: Hosyond Amazon ASIN B0H28X8SQ4 / LCDwiki ES3C35P, 320×480 portrait ST77922 QSPI display, ST7123-compatible integrated capacitive touch, ESP32-S3 N16R8. The connected unit's ROM identification confirmed ESP32-S3 rev v0.2 and **16 MB quad flash**, MAC `cc:68:c7:8e:76:68`. The board documentation specifies 8 MB octal PSRAM; the build selects qio_opi memory, but the runtime UI uses a small internal DMA buffer and does not depend on PSRAM for rendering.

Firmware has been compiled for this target, exercised with real LVGL widgets in a native headless test, and **flashed and smoke-tested on the connected board**. USB serial input/output commands respond, the display renders, and the user confirmed that touch controls respond at the correct locations (2026-12-14). Keep a full factory-flash backup before the first installation if you want to restore the original demo. Choose **ES3C35P touchscreen � 16 MB** in the browser installer; the Super Mini option uses a different flash layout.

Hardware connections used by the driver:

| Function | GPIO / address |
|---|---|
| Display CS / clock | 10 / 12 |
| QSPI D0 / D1 / D2 / D3 | 11 / 13 / 14 / 9 |
| Backlight, active high | 41 |
| Touch SDA / SCL | 38 / 39, hardware I²C controller 1 |
| Touch reset | 48, active low |
| Touch controller | I²C 0x55, 16-bit register addressing |
| Amplifier disable | GPIO1 high |

Touch uses a 100 kHz I²C clock with a 50 ms transaction timeout. Startup initializes the bus, drives reset high for 5 ms, low for 10 ms, then high for 200 ms before polling readiness. Detection retries up to ten times with 50 ms spacing. These settings resolved the initially unresponsive controller on the connected unit. Touch is polled, so GPIO47 interrupt is unused. Audio, SD and RGB LED are not initialized. QSPI runs at 40 MHz. Display/backlight initialization is independent of touch detection, so a missing touch controller cannot leave an otherwise-working display dark. The panel remains in native portrait orientation, avoiding controller-specific landscape mirroring. A first installation may require a complete USB/power disconnect: the LCD reset is tied to CHIP_PU and a USB reset alone may leave previous panel state intact.

## Build and install

```sh
pio run -e touch-s3
```

After backing up the factory image, upload with:

```sh
pio run -e touch-s3 -t upload --upload-port COM13
```

Use your current port, not necessarily COM13. BOOT held while tapping RESET enters download mode. This target uses `partitions-touch.csv` and a 16 MB flash header; do not flash its images onto the Super Mini. Conversely, use `pio run -e s3` for the original hardware controller. The default build remains `s3`.

The touch partition table places `inputcfg` at 0x710000 with 128 KB of NVS. The original firmware's configuration is not implicitly imported from an unrelated factory partition layout. Import an exported JSON configuration explicitly. The browser installer and generated `_site/` package include both boards. Select **ES3C35P touchscreen � 16 MB**, or open the installer with `?board=touch-s3`. CI builds and tests both targets before deploying, and also saves the touchscreen images and UI previews as an artifact. Other display models require their own driver and pin profile.

## Configure and use

Join **Input Studio** (password **configure-me**) and open http://192.168.4.1. Import `examples/touchscreen-demo.json` and save to see buttons, a rotary, a selector, virtual outputs and the built-in RGB LED across multiple pages. Existing `inputs` and `lights`/`outputs` files remain accepted, with the same validation and serial commands. Explicit Virtual assignments have no electrical effect; GPIO, MCP23017 and RGB sources drive real hardware. The web editor loads this board’s physical pin profile from /api/profile.

- **Buttons/switches:** touch actions use the same dispatcher as physical changes and serial/web simulation.
- **Rotaries:** sliders emit detents, with single-detent −/+ controls and queue backpressure handling.
- **Selectors:** labeled dropdowns show and simulate multi-position switch positions.
- **Digital/PWM/servo outputs:** indicators and controls follow real output state, including timed PWM fades.
- **WS2812/built-in RGB:** color/brightness indicators, brightness slider and six-preset Color button. Web/serial additionally expose per-pixel writes.

Consecutive buttons appear as centered square tiles with their IDs in the center, using up to four buttons per row. Four buttons prefer a larger 2x2 grid when space permits; mixed pages use denser rows to minimize page count. Switches, selectors, rotaries and outputs use centered compact tiles with up to two per row. Rotaries retain their sliders and single-detent buttons; outputs retain status circles and their appropriate controls. Navigation appears only when needed, and only the current page's widgets are created. Replacing configuration resets outputs and rebuilds the display. Disabling the Wi-Fi GUI leaves local touch controls, physical I/O and serial active; pausing inputs leaves output control and fades active.

## Tests

```sh
# First build the target to install its pinned LVGL/ArduinoJson dependencies.
pio run -e touch-s3
g++ -std=c++17 tests/touch_model.test.cpp -o work/touch-model
work/touch-model
python scripts/test_touch_ui.py
```

The headless UI test needs GCC/G++ on Linux, or an MSVC developer command prompt on Windows. It compiles pinned LVGL 8.4.0, dispatches real LVGL widget events and writes `work/touch-inputs.ppm` / `work/touch-outputs.ppm` renders. Tests cover press/release/cancel, pause, switch state, detents, output indicators, page bounds, all 262 mappings and configuration rebuild. The touch model test covers short/invalid reports, coordinate scaling, queue limits and recentring.

## Driver references

- Board pinout and display specifications: https://www.lcdwiki.com/3.5inch_ESP32-S3_Display
- Vendor QSPI protocol and panel register reference: https://github.com/ydedox/st77922/tree/main/Example_01_Simple_test
- Hardware-reconciled ST77922 initialization register data: https://github.com/jlmeredith/ES3C35P/blob/main/esphome/st77922-init-sequence.yaml
- ST7123 register layout: https://github.com/esphome/esphome/blob/dev/esphome/components/st7123/touchscreen/st7123_touchscreen.h

`touch_board.h` is a small project-specific driver, using the SPI APIs in the project's pinned ESP32 Arduino core. `touch_panel_init.h` records panel register values rather than bundling a vendor firmware executable. LVGL is pinned to 8.4.0 (MIT license, retained in the dependency package).

## Live diagnostics

`touch-status` returns persistent initialization and runtime diagnostics, including display/touch readiness, initialization stage, SPI error, backlight state, rendered frame count, heap, I²C read counts/failures, and detected bus addresses. On the smoke-tested unit, `i2cDevices:[24,40,85]` corresponds to 0x18, 0x28 and 0x55, with `ready:true`, `panelReady:true`, `touchReady:true` and no touch read failures.

`touch-retry` reruns the touch startup sequence without resetting the application, changing configuration or interrupting the display. A failed touch probe leaves web/serial access and display rendering available. These commands return a touchscreen-build-required error on the original Super Mini target.

The USB upload process may leave `RTC_CNTL_FORCE_DOWNLOAD_BOOT` asserted, causing the board to remain in download mode after its automatic reset. A full power cycle clears it. During development, this was also cleared through the ROM loader's masked `write_mem` operation at RTC register `0x6000812c` (value 0, mask 1), followed by a hard reset; this changes volatile RTC state, not flash or eFuses. This allowed subsequent diagnostic uploads to start without another manual power cycle.
