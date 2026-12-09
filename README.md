# ESP32-S3 Input Studio

Configurable buttons, switches and paired quadrature encoders with serial messages or USB keyboard actions. The S3 hosts its own mobile-friendly web editor and simulator, following the access-point/embedded-page pattern in [ScoreboardRestoration](https://github.com/williamrjackson/ScoreboardRestoration/). The message syntax is inspired by [ButtonEvents](https://gist.github.com/williamrjackson/94dc3bafc02890cec27367c2b60f21c1).

## Board status

Designed and tested on an **ESP32-S3 Super Mini**. The project uses the S3 DevKitC base definition with explicit 4 MB flash and partition overrides, without PSRAM. Windows currently exposes Espressif serial/JTAG interfaces, confirming native USB connectivity; keyboard enumeration must be tested after uploading this firmware. The configurable GPIO subset matches the photographed edge pins 1–13, with GPIO3 requiring explicit boot-pin acknowledgement. GPIO19/20 are reserved for native USB. The earlier C3 target is superseded.

## Build and run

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

## Wiring and mappings

Use printed **GPIO numbers**, not header positions. Default button: GPIO1 to GND. Default encoder: A on GPIO6, B on GPIO8, common to GND. Internal pull-ups are enabled. These pins are visible on the supplied board photos. Extra underside pads are omitted from this first board profile. A and B are encoder phases: neither pin independently means clockwise or counterclockwise. Swap A/B or the two messages if direction is reversed.

Buttons and switches have press/release messages, active-low polarity and 0–1000 ms debounce. A switch uses the same stable edge logic as a button. Encoders support 1, 2 or 4 transitions per output; use 4 initially. A rotary push switch is a separate button mapping. Maximum 12 logical inputs; every pin must be unique. Messages are single lines up to 128 UTF-8 bytes.

## Output actions

* `Hello` sends `Hello` followed by CRLF over USB CDC serial.
* `type:Hello\n` types Hello then Enter. Literal `\n` is interpreted as Enter. Choose US QWERTY or US Dvorak to match the active host layout; non-ASCII text is not supported. Configuration property `keyboardLayout` accepts `us` (default) or `dvorak`.
* `ascii:CTRL+a, ENTER` presses Ctrl+A, releases the keys, then taps Enter.
* `ascii:ctrl+97, 161` uses the Arduino keyboard numeric key-code convention from the gist. Printable ASCII and named keys are clearer than raw numbers.
* Named keys: CTRL, SHIFT, ALT, GUI/WIN, ENTER/RETURN, TAB, ESC, BACKSPACE, CAPS/CAPSLOCK, INS/INSERT, DEL/DELETE, HOME, END, PAGEUP, PAGEDOWN, UP, DOWN, LEFT, RIGHT, MENU, F1–F12.
* An empty message emits nothing.

Keyboard actions run in a separate task with an eight-message queue. Queue overflow rejects the new event. Keys are released after every chord and action. Pause prevents new events; it does not cancel already queued keyboard actions. No automatic mouse movement/clicking is implemented.

## Serial configuration

Commands are case-sensitive at 115200. CR, LF and CRLF endings are accepted. Fixed commands (`status`, `help`, `pause`, `unpause`, `save`) also execute after 300 ms of inactivity without a line ending. JSON and parameterized commands require CR/LF. Backspace edits the pending line; Escape clears it. Replies start with `# ` so host software can distinguish them from normal event messages (avoid this prefix in your own messages). This is a new generalized protocol, not a drop-in implementation of the original ButtonBox's fixed `1:`/`RMin:` commands.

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
* `GET /api/events?after=0` — recent event records and pause status; ring buffer holds 32 events.

Local preview uses unsaved editor values and emits no hardware actions. Check **Send simulated events to device outputs** to exercise the saved device mappings through the same action dispatcher as physical inputs. HID simulation types into the focused host application. Live monitor shows physical/web/serial events, not raw electrical levels. Simulated events bypass electrical debounce and quadrature decoding.

## Validation and limits

Run `node tests/web.test.cjs` for editor validation and simulation tests, then `pio run` for firmware compilation. Physical USB enumeration, pin wiring, keyboard behavior, debounce and encoder direction require board testing. Encoder decoding currently polls GPIO; very fast encoders can lose transitions while HTTP or flash operations execute. This is intended for manual controls, not high-speed counting. Use hardware pulse counting or an interrupt-backed decoder for that application.

Suggested hardware acceptance: verify USB keyboard+serial enumeration; press/release one button; turn ten detents in each direction; confirm the serial counts and direction; change a message by serial and web; power-cycle to verify persistence; verify local preview emits nothing; enable live simulation and compare it with physical actions.
