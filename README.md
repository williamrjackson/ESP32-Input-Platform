# ESP32-S3 Input Studio

Configurable buttons, switches and paired quadrature encoders with serial messages or USB keyboard actions. The S3 hosts its own mobile-friendly web editor and simulator, following the access-point/embedded-page pattern in [ScoreboardRestoration](https://github.com/williamrjackson/ScoreboardRestoration/). The message syntax is inspired by [ButtonEvents](https://gist.github.com/williamrjackson/94dc3bafc02890cec27367c2b60f21c1).

## Touchscreen version and shared I/O

A separate LVGL build supports the Hosyond/LCDwiki ES3C35P 3.5-inch ESP32-S3 touchscreen. It creates paged touch controls and live indicators while retaining real GPIO, MCP23017, digital/PWM/servo and addressable RGB support. Both builds share the same configuration and serial protocol. Explicit Virtual sources are available in either build.

**New in both builds:** WS2812 strips (whole-strip color/brightness and per-pixel control), the board-specific built-in RGB LED, and multi-position selectors including ON–OFF–ON center-off switches. See [shared I/O configuration and commands](docs/io.md).

Build with `pio run -e touch-s3` or `pio run -e s3`. See [touchscreen setup and hardware status](docs/touchscreen.md) and [demo configuration](examples/touchscreen-demo.json). The browser installer offers a board selector for the 4 MB Super Mini and 16 MB ES3C35P touchscreen.

## Board status

Designed and tested on an **ESP32-S3 Super Mini**. The project uses the S3 DevKitC base definition with explicit 4 MB flash and partition overrides, without PSRAM. Windows currently exposes Espressif serial/JTAG interfaces, confirming native USB connectivity; keyboard enumeration must be tested after uploading this firmware. The configurable GPIO subset matches the photographed edge pins 1–13, with GPIO3 requiring explicit boot-pin acknowledgement. GPIO19/20 are reserved for native USB. The earlier C3 target is superseded.

## Build and run

A browser-based USB installer is included in `installer/`. Build it with `python scripts/build_installer.py`; deploy the generated `_site/` folder. The GitHub Actions workflow builds and publishes it to **https://williamrjackson.github.io/ESP32-Input-Platform/** on pushes to `master`/`main` after Pages is configured to use GitHub Actions. See [installer hosting and update instructions](installer/README.md) for the one-time setup, settings preservation and browser requirements.

Install PlatformIO, open this directory, and run:

```sh
pio run
pio run -t upload
pio device monitor -b 115200
```

Use the board's **native USB/OTG** port for HID and CDC serial, not a USB-to-UART bridge port. Build uses USB mode 0 (TinyUSB) and CDC on boot for a composite keyboard/serial device. If needed, enter ROM download mode by holding BOOT while resetting; follow the board's instructions. Nothing in this project automatically flashes hardware.

Connect to Wi-Fi **Input Studio**, password **configure-me**, then visit **http://192.168.4.1/** (or http://ESP32InputStudio.local/ where mDNS works). Set `DEVICE_ID` in `src/main.cpp` to change the Wi-Fi name and hostname. The hostname strips characters other than ASCII letters, digits, and internal hyphens, is limited to 63 characters, and falls back to `inputstudio` if empty. Change `AP_PASSWORD` before regular use. The API is available to anyone connected to that AP; do not expose it to an untrusted network.

The captive portal uses wildcard DNS and redirects common Android, Apple and Windows HTTP connectivity probes to the setup page. Your OS may show a sign-in notification or open a captive-portal window when joining the AP. Automatic presentation depends on OS settings and cached network state; reconnect to the AP if needed. The AP provides no Internet access. HTTPS-only sites and encrypted DNS are not intercepted; use http://192.168.4.1/ if the portal does not appear. Unknown `/api/` paths retain JSON 404 responses.

Open `web/index.html` directly in a browser for an offline editor/simulator. Offline saves stay in browser storage; export/import JSON to move configurations. Device saves persist in NVS flash. The web page is embedded automatically at build time; there is no separate filesystem upload.

The page opens in **view mode** with configuration controls disabled so touch scrolling cannot focus a text field. Tap **Edit configuration** to enable controls, then tap the field you want to edit; entering edit mode does not focus any field automatically. **Done editing** or a successful save returns to view mode and dismisses focus. Returning to the page also resets view mode. The simulator, event monitor and JSON import/export remain usable in view mode. The serial command is displayed as selectable text rather than a text box. iOS captive-portal keyboard behavior still requires testing on the actual phone.

## Exhibit operation: disable Wi-Fi over serial

Send **`disable-gui`** from the exhibit application after opening USB serial. The device stops HTTP, captive DNS and mDNS, disconnects connected Wi-Fi clients, and turns the Wi-Fi radio off. This removes the access point rather than merely hiding its name. Physical buttons, encoders, MCP23017 inputs, USB keyboard actions and serial configuration continue to run. It does not pause inputs or change saved mappings.

```text
disable-gui
# OK gui disabled
gui-status
# {"guiEnabled":false}
enable-gui
# OK gui enabled
```

Commands are case-sensitive. CR/LF is recommended; these commands also support the 300 ms idle boundary. Repeating `disable-gui` or `enable-gui` is safe. A failed radio shutdown returns `# ERROR unable to turn Wi-Fi off`; startup failure returns `# ERROR unable to enable gui`. The disabled state is **session-only**: reset/power cycling enables the GUI again, and the exhibit application should resend `disable-gui` whenever it reconnects after a board restart. Use `enable-gui` over USB for maintenance without rebooting. There is no web endpoint that re-enables Wi-Fi.

For a Unity application that already owns an open `System.IO.Ports.SerialPort`:

```csharp
// Run after connecting to the board. Keep the port open to receive input events.
serialPort.NewLine = "\n";
serialPort.WriteLine("disable-gui");
// The receive loop should wait for "# OK gui disabled" and handle any
// "# ERROR ..." reply. Repeat this setup whenever the board reconnects.
```

This is an operational lockout for Wi-Fi visitors. USB serial remains a trusted maintenance channel. The AP is visible between device boot and receipt of the launch command.

## Wiring and mappings

Use printed **GPIO numbers**, not header positions. Default button: GPIO1 to GND. Default encoder: A on GPIO6, B on GPIO8, common to GND. Internal pull-ups are enabled. These pins are visible on the supplied board photos. Extra underside pads are omitted from this first board profile. A and B are encoder phases: neither pin independently means clockwise or counterclockwise. Swap A/B or the two messages if direction is reversed.

Buttons and switches have press/release messages, active-low polarity and 0–1000 ms debounce. A switch uses the same stable edge logic as a button. Encoders support 1, 2 or 4 transitions per output; use 4 initially. A rotary push switch is a separate button mapping. Maximum 123 logical inputs, subject to available pins and a 48000-byte configuration limit; every pin must be unique within its source. Messages are single lines up to 128 UTF-8 bytes.

## MCP23017 expansion

Supports **up to eight MCP23017 boards on one shared I²C bus**, one at each unique address from `0x20` through `0x27`. Each board provides **14 usable button/switch inputs: GPA0–GPA6 and GPB0–GPB6**. GPA7 and GPB7 are output-only according to Microchip's current documentation and cannot be assigned to inputs. GPA7 and GPB7 can be assigned to lights. Unassigned GPA7/GPB7 pins are held low as outputs; leave those unconnected. Encoders remain on ESP32 GPIO.

With all eight boards enabled, 112 expander inputs and up to 11 local GPIO inputs fit within the 123-logical-input limit (two local pins are reserved for I²C). The 48000-byte JSON limit still applies; very long messages may reach it before all pins are assigned.

1. Connect every board's **power to 3.3 V**, **GND to ESP32 GND**, **SDA to GPIO2** and **SCL to GPIO4**, or choose another unused SDA/SCL pair. All boards share these lines. For bare chips, connect both VSS pins, decouple VDD, hold RESET high and tie address inputs to defined levels.
2. Give each board a unique hardware address with its A0/A1/A2 pins or jumpers. `address = 0x20 + A0 + 2*A1 + 4*A2`, where a high bit is 1. Follow the breakout's schematic.
3. Tap **Edit configuration**, scroll to **Supplemental expansion boards** at the bottom, and open it. Enable expansion, choose SDA/SCL, and check each address in use. These settings are collapsed by default because most controllers only need local GPIO.
4. Add a button/switch, choose **Pin source → MCP23017**, select its **Expansion board** address and pin, then set its messages. Wire switches between the selected input and GND with **Internal pull-up** and **Active low** enabled. Save configuration (the bottom section has a save button too).

SDA/SCL need pull-ups to **3.3 V**, often supplied on breakouts. Pull-ups on multiple boards are in parallel: assess the combined resistance and disable excess resistors as needed. Keep wiring short and test the complete installed cable layout. INTA/INTB are not used. No extra library is needed; the driver uses `Wire` at 100 kHz.

Pins are unique **per board**: `0x20/GPA0`, `0x21/GPA0`, and ESP32 GPIO1 are independent assignments. Duplicate board addresses, duplicate pins on the same board, disabled/missing board references, I²C/local GPIO conflicts, and GPA7/GPB7 input assignments are rejected in both firmware and editor. Remove or reassign a board's inputs before disabling it.

Hardware status lists each saved board independently. Missing/failed I²C samples do not produce presses or releases. Polling is round-robin, with at most one board read per input-poll pass; a connected board is sampled no more often than every 5 ms. Missing boards retry roughly once per second. Recovery restores pull-ups and baselines levels without emitting phantom events. Input transitions during disconnection cannot be recovered. A physically shorted I²C bus can affect all devices sharing it.

Existing GPIO-only configurations work unchanged. Valid original single-board JSON (`mcp23017.address`) automatically migrates to a `boards` array and adds that address to its expander mappings. **Old mappings to GPA7 or GPB7 are rejected, never silently reassigned.** Export a backup and reassign those pins before upgrading. If a saved configuration is invalid, the board uses its defaults and reports the reason in the web status response.

The settings work through web save, JSON import/export and serial `config:`. Expander input `address` is required in the new format. Pin numbers 0–6 mean GPA0–GPA6, and 8–14 mean GPB0–GPB6; 7 and 15 are forbidden. For example:

```json
{
  "version": 1,
  "allowStrapping": false,
  "mcp23017": {
    "enabled": true, "sda": 2, "scl": 4,
    "boards": [{"address": 32, "enabled": true}, {"address": 33, "enabled": true}]
  },
  "inputs": [
    {"id": "extraButton", "type": "button", "source": "mcp23017", "address": 32, "pin": 0,
     "pullup": true, "activeLow": true, "debounce": 20, "press": "START", "release": ""},
    {"id": "extraSwitch", "type": "switch", "source": "mcp23017", "address": 33, "pin": 14,
     "pullup": true, "activeLow": true, "debounce": 20, "press": "ON", "release": "OFF"}
  ]
}
```

See the [Microchip datasheet](https://ww1.microchip.com/downloads/aemDocuments/documents/APID/ProductDocuments/DataSheets/MCP23017-Data-Sheet-DS20001952.pdf) for electrical details and output-only pin restrictions.

### Configuration storage upgrade

`partitions.csv` keeps the original bootloader, app/OTA and default NVS offsets. It assigns 128 KiB of previously unused filesystem space to a dedicated `inputcfg` NVS partition, leaving the remaining SPIFFS area smaller. Flash the **partition table together with the new firmware**; updating only the application is insufficient. Valid saved settings are read from the original NVS namespace and copied to `inputcfg` on first boot. The original copy is retained. This project does not use SPIFFS; back up any filesystem added in a custom fork before adopting this partition table. The original firmware cannot read later changes stored in `inputcfg` if you downgrade.

## Output actions

* `Hello` sends `Hello` followed by CRLF over USB CDC serial.
* `type:Hello\n` types Hello then Enter. Literal `\n` is interpreted as Enter. Choose US QWERTY or US Dvorak to match the active host layout; non-ASCII text is not supported. Configuration property `keyboardLayout` accepts `us` (default) or `dvorak`.
* `ascii:CTRL+a, ENTER` presses Ctrl+A, releases the keys, then taps Enter.
* `ascii:ctrl+97, 161` uses the Arduino keyboard numeric key-code convention from the gist. Printable ASCII and named keys are clearer than raw numbers.
* Named keys: CTRL, SHIFT, ALT, GUI/WIN, ENTER/RETURN, TAB, ESC, BACKSPACE, CAPS/CAPSLOCK, INS/INSERT, DEL/DELETE, HOME, END, PAGEUP, PAGEDOWN, UP, DOWN, LEFT, RIGHT, MENU, F1–F12.
* An empty message emits nothing.

Keyboard actions run in a separate task with an eight-message queue. Queue overflow rejects the new event. Keys are released after every chord and action. Pause prevents new events; it does not cancel already queued keyboard actions. No automatic mouse movement/clicking is implemented.

## Serial configuration

Commands are case-sensitive at 115200. CR, LF and CRLF endings are accepted. Fixed commands (`status`, `help`, `pause`, `unpause`, `save`, `disable-gui`, `enable-gui`, `gui-status`) also execute after 300 ms of inactivity without a line ending. JSON and parameterized commands require CR/LF. Backspace edits the pending line; Escape clears it. Replies start with `# ` so host software can distinguish them from normal event messages (avoid this prefix in your own messages). This is a new generalized protocol, not a drop-in implementation of the original ButtonBox's fixed `1:`/`RMin:` commands.

```text
status
pause
unpause
simulate:button1:press
simulate:rotaryA:ccw
save
```

`config:{JSON}` validates, saves and applies a complete configuration. `temp:{JSON}` applies without saving; `save` persists it later. Invalid configurations leave the previous mapping intact. Export JSON or copy the generated serial command from the web editor.

Example (send as one line after `config:`):

```json
{"version":1,"allowStrapping":false,"inputs":[{"id":"button1","type":"button","pin":1,"pullup":true,"activeLow":true,"debounce":20,"press":"Message One","release":""},{"id":"rotaryA","type":"encoder","pin":6,"pinB":8,"pullup":true,"debounce":0,"steps":4,"cw":"+","ccw":"-"}]}
```

## Web API and simulation

* `GET /api/config` — active configuration.
* `POST /api/config` — validate, persist and apply full JSON configuration.
* `POST /api/simulate` — `{"id":"rotaryA","action":"cw"}`.
* `GET /api/events?after=0` — recent event records, pause status and `mcp23017: {enabled, boards: [{address, enabled, connected}]}`; ring buffer holds 32 events.

Local preview uses unsaved editor values and emits no hardware actions. Check **Send simulated events to device outputs** to exercise the saved device mappings through the same action dispatcher as physical inputs. HID simulation types into the focused host application. Live monitor shows physical/web/serial events, not raw electrical levels. Simulated events bypass electrical debounce and quadrature decoding.

## Validation and limits

Run `node tests/web.test.cjs` for editor validation and simulation tests, then `pio run` for firmware compilation. Physical USB enumeration, pin wiring, keyboard behavior, debounce and encoder direction require board testing. Encoder decoding currently polls GPIO; very fast encoders can lose transitions while HTTP or flash operations execute. This is intended for manual controls, not high-speed counting. Use hardware pulse counting or an interrupt-backed decoder for that application.

The input-only I²C driver has host tests with a fake `Wire` transport for register setup, GPA/GPB byte ordering, failed/short reads, recovery, eight address spaces, shared-bus isolation and clock rollover. With a C++17 compiler, run `g++ -std=c++17 -Itests/fakes tests/mcp23017.test.cpp -o work/mcp-test` then `work/mcp-test` (create `work/` first). On Windows, from a Visual Studio Developer Command Prompt: `cl /EHsc /std:c++17 /Itests\fakes tests\mcp23017.test.cpp /Fework\mcp-test.exe /Fowork\mcp-test.obj`, then `work\mcp-test.exe`.

MCP23017 hardware acceptance still requires a connected expander: test press/release on GPA0 and GPB6 on several addresses, verify switch polarity and debounce, restart to check persistence, and verify disconnect/reconnect causes no phantom events. Simulation exercises the configured messages without requiring an expander, but does not test electrical inputs or I²C.

Suggested hardware acceptance: verify USB keyboard+serial enumeration; press/release one button; turn ten detents in each direction; confirm the serial counts and direction; change a message by serial and web; power-cycle to verify persistence; verify local preview emits nothing; enable live simulation and compare it with physical actions.

Firmware configuration validation also has host tests using the same validation code as the ESP32. After `pio run` installs ArduinoJson, compile `tests/config_validation.test.cpp` with `tests/fakes` and `.pio/libdeps/s3/ArduinoJson/src` on the include path. These tests validate eight boards/123 mappings, reserved pins, conflicts and legacy migration. `tests/gui_access.test.cpp` uses `tests/gui-fakes` to test Wi-Fi GUI shutdown/recovery independently. The expanded partition table and physical eight-board setup still require on-device acceptance testing; host tests do not verify electrical behavior or NVS migration on hardware.


## Outputs: digital, PWM and servo

Under **Edit configuration → Outputs**, add an output ID, choose its pin source and pin, then select a native output mode. MCP23017 outputs are digital only. All 16 expander pins support outputs, including GPA7/GPB7. Native outputs use the existing GPIO1–13 profile and GPIO3 acknowledgement. Inputs, outputs and I²C cannot share pins. Input/output IDs use separate namespaces, so a button and its output can both be named `start`.

- **Digital:** on/off, native GPIO or MCP23017, optional active-low polarity.
- **PWM:** native GPIO duty percentage, optional timed fade, configurable integer frequency **50–40000 Hz**. Default frequency remains **1000 Hz** for old configurations.
- **Servo:** native active-high position pulses at **50 Hz**, calibrated pulse limits, with pulses disabled until commanded. Position commands are immediate; there is no servo motion ramp in this version.

Startup and applying configuration turn digital/PWM outputs off and disable servo pulses. Runtime values and fades are never persisted. MCP23017 recovery also restores that board's outputs to off; commands to unavailable boards return errors and are not queued. An unreachable board may retain its last physical output until communication or power is restored.

### Configuration compatibility

Existing `lights` arrays, `light:ID:on/off`, `light-status`, `/api/lights`, `pwm:ID:percent[:seconds]` and `pwm-status` remain supported. The web UI calls these general-purpose outputs. New configuration files may use `outputs` instead of `lights`; use one array name, not both. Firmware normalizes `outputs` into the historical `lights` storage/export field, so serial `status` and exported JSON still use `lights`. Omitted mode or `"mode":"onoff"` means digital, as before.

```json
{
  "version": 1,
  "inputs": [],
  "outputs": [
    {"id":"start", "source":"gpio", "pin":5, "mode":"onoff", "activeLow":false},
    {"id":"fan", "source":"gpio", "pin":6, "mode":"pwm", "frequency":25000},
    {"id":"axis", "source":"gpio", "pin":8, "mode":"servo", "minUs":1000, "maxUs":2000}
  ]
}
```

Servo `minUs` and `maxUs` default to 1000 and 2000 µs, mapping nominal 0° and 180° respectively. They must be integers with **500 ≤ minUs < maxUs ≤ 2500**. Match these settings to the servo's supported travel; the angle is a command, not measured position. Servo signals do not accept active-low polarity or a frequency other than 50 Hz. Continuous-rotation servos interpret pulse widths as speed/direction rather than position.

### Serial control from Unity

Send newline-terminated commands over the existing USB serial connection at 115200 baud:

```text
output:start:on
output:start:off
output-status
pwm:fan:75
pwm:fan:25:2.5
pwm-status
servo:axis:90
servo:axis:off
servo-status
```

`output:` is an alias for the existing `light:` command. Successful writes return `# OK`; rejected writes return `# ERROR <reason>`. A fade is acknowledged when accepted, before completion. Commands remain available with `pause` or `disable-gui` active, and fades keep running. They do not generate HID actions or input messages. Writes appear in the event monitor.

PWM target percentages accept decimals from 0–100. Optional duration accepts fractional seconds from 0–86400 and defaults to zero (immediate). Fades interpolate linearly in duty percentage without blocking input handling. A new command starts from the current percentage. Digital On/Off commands on a PWM output immediately set 100%/0% and cancel a fade. Invalid commands leave the previous value/fade unchanged.

Servo commands accept decimal angles from 0–180. `servo:axis:off` stops pulses and holds the signal low. It does not switch off the servo's external power. Digital/PWM commands reject servo outputs; use the dedicated servo commands to avoid unintended position changes.

Example status replies:

```text
# {"pwm":[{"id":"fan","available":true,"percent":37.5,"frequency":25000,"target":75,"fading":true}]}
# {"servo":[{"id":"axis","available":true,"enabled":true,"angle":90,"pulseUs":1500}]}
```

`pwm-status` reports the current interpolated percentage rounded to two decimals, not just the target or an electrical measurement. Disabled servos report `enabled:false`, `angle:null` and `pulseUs:null`. `output-status` and legacy `light-status` include both `outputs` and legacy `lights` arrays containing ID, availability and boolean `on` (servo pulse enable state for servos). Unavailable digital/PWM output states are `null`.

Unity/C# with an already-open serial port:

```csharp
port.Write("output:start:on\n");
port.Write("pwm:fan:75:2.5\n");
port.Write("servo:axis:90\n");
port.Write("servo:axis:off\n");
```

### Web control and hardware resources

The simulator offers digital On/Off, PWM target/fade, and servo position/disable controls. Local preview causes no hardware actions. Enable **Send simulated events to device outputs** to control saved device assignments. Status updates leave target controls in place while editing.

HTTP endpoints:

| Endpoint | POST body / GET result |
|---|---|
| `/api/outputs` (alias `/api/lights`) | POST `{"id":"start","on":true}`; GET outputs and legacy lights status |
| `/api/pwm` | POST `{"id":"fan","percent":75,"seconds":2.5}` (seconds optional); GET PWM status |
| `/api/servo` | POST `{"id":"axis","enabled":true,"angle":90}` or `{"id":"axis","enabled":false}`; GET servo status |

`/api/events` also includes output, PWM and servo status. Configuration accepts up to 139 outputs, subject to free pins and the existing 48000-byte limit.

PWM and servo share the [S3's eight LEDC channels and four timers](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/ledc.html). This firmware uses the Arduino core's paired-channel timer mapping: each timer can drive two outputs at the same frequency. Validation requires the sum of `ceil(outputs_at_frequency / 2)` across frequency groups to be at most four. For example, eight outputs at one frequency fit; five different frequencies do not. Servos share the 50 Hz group with any PWM outputs set to 50 Hz. Changing one output never silently changes another output's frequency.

Duty resolution is 13 bits at 50 Hz, 12 bits at 51–19000 Hz, and 10 bits above 19000 Hz. Hardware quantizes duty accordingly. Active-low PWM inverts the physical signal while keeping 0% logically off. Servo pulses use approximately 2.44 µs steps. Runtime status reports unavailable channels if hardware setup fails.

**Wiring:** GPIOs provide logic signals. Use a suitable driver, current-limiting components and external power for the connected device; share ground and keep external supply voltage off GPIO pins. Motor/fan drivers must support the selected PWM frequency. Firmware preloads inactive levels before enabling outputs, but external drivers should be biased inactive during reset when pins may float. Servos require an adequate external supply; disabling their signal does not guarantee torque release. Generic digital/PWM control does not add motor direction, braking, fan startup boost, speed feedback or device-specific electrical interfaces.


## Configuration name

Set the optional top-level `"name":"Train Symphony"` in a configuration, or use **Configuration name** in the web editor and save. The name appears in serial `status`, JSON exports, the web page title and the touchscreen heading. Missing or empty names display **Input Studio**, preserving existing configurations. Names are single-line strings of at most 64 UTF-8 bytes. Long touchscreen titles scroll within the header. The name identifies the configuration; the Wi-Fi access-point name remains controlled by `DEVICE_ID`.

For serial changes, retrieve the full configuration with `status`, add/update `name`, then send the complete single-line `config:{...}` followed by LF/CRLF. Preserve existing inputs/outputs; a standalone name-only object is not a configuration patch.


### Legacy 16-button / 16-LED serial protocol

Set `serialProtocol:"bitmask16"` to emulate the original Train Symphony controller. This requires exactly 16 buttons/switches and 16 digital outputs. The first input/output in each array is the leftmost character; IDs and GPIO numbers do not determine channel order. Sources can be native GPIO, MCP23017 or virtual. Per-input serial/HID messages are ignored in this mode. Omit the setting or select `events` for the usual messages. The web editor includes a protocol selector.

The device sends `0000000000000000` followed by CRLF approximately every 20 ms over USB serial. Each `1` means held; independent states preserve simultaneous presses. At USB CDC, the host can open the port at the original 9600 baud (the physical USB transfer rate is independent of that setting). Enable DTR on the USB serial port, e.g. Unity/.NET `SerialPort.DtrEnable = true`; RTS is not required. It receives exactly 16 binary characters plus LF/CRLF to control the LEDs, with no acknowledgement. A complete 16-character frame without a newline is also accepted after 10 ms idle. Send newline-delimited frames for reliable framing; malformed or incomplete binary lines leave all outputs unchanged. All outputs start off. Explicit management commands such as `status` still return their normal `#` responses; an unmodified activity should send only LED frames.

Import [the Train Symphony simulator](examples/16-button-simulator.json) for 16 virtual buttons and 16 virtual LEDs. Each button has `touchLatch:true`: tap once to hold and again to release, allowing several held buttons across pages despite the display UI using a single touch pointer. Physical buttons remain momentary and support simultaneous presses normally. The web simulator's separate Press/Release actions can also hold several inputs. Disable tap-to-hold for normal momentary touchscreen buttons. No physical GPIO is driven by this example.


### Button backlights

A digital output can include `"buttonId":"button1"` to associate it with an input whose type is `button`. Choose the button under **Button backlight** in the output editor. Each button supports one linked digital output. Missing IDs, duplicate links and non-digital backlights are rejected. Blank/omitted associations retain standalone output tiles. Existing configurations do not change automatically.

The touchscreen replaces a linked output tile with a small dot on its button: amber means on; gray means off or unavailable. Pressed/held button color remains independent. Associations do not switch outputs automatically or change GPIO, output IDs, serial commands, or 16-channel ordering. The web simulator also shows the linked indicator and retains output controls for testing. Train Symphony's example associates `led1` with `button1`, through `led16` with `button16`, giving a single 4x4 touchscreen page.
