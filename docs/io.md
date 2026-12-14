# Shared I/O: native pins, virtual controls, WS2812 and selectors

Both `s3` and `touch-s3` use the same input/output model, web editor and serial protocol. The touchscreen adds local controls; it no longer replaces physical I/O. A `source:"virtual"` mapping remains available in either build for screen/web-only inputs and simulated digital/PWM/servo outputs. Physical mappings and screen/serial simulation dispatch the same messages and update the same indicators.

## Board pin profiles

| Resource | Super Mini | ES3C35P touchscreen |
|---|---|---|
| Native GPIO | 1–13 | 43/44 (UART header), 45/46 (expansion), 0 (BOOT button) |
| Boot-pin acknowledgement | GPIO3 | GPIO0, GPIO45, GPIO46 |
| Built-in WS2812 | GPIO48 | GPIO40 |
| MCP23017 I²C | Two distinct GPIO1–13 | Fixed SDA38 / SCL39, shared with touch |

The touchscreen reserves all display, touch, USB, flash/PSRAM, audio, SD and battery pins. GPIO43/44 are usable as GPIO when their UART function is unused. GPIO45/46 are strapping pins; external wiring must preserve the required levels during reset. GPIO0 is the onboard BOOT button. Native digital/PWM/servo support uses only pins offered by the selected board profile. WS2812 data pins use the same profile, except the dedicated Built-in RGB LED source selects its board-specific pin automatically.

MCP23017 retains all eight addresses, fourteen input-capable pins per board and sixteen output-capable pins per board. Its bus is never shut down or remapped on the touchscreen while the touch controller is using it. All operations run on the application loop; changing expansion configuration preserves touch operation.

### Upgrade from the first virtual-only touchscreen build

On first boot, saved configurations without `ioProfile:"touch-s3"` have their original GPIO/MCP input/output assignments changed to `source:"virtual"`, and physical MCP expansion is disabled. IDs, messages, modes and original pin metadata remain intact. This prevents old logical GPIO10/12 assignments from driving the panel. Choose real GPIO/MCP sources explicitly in the editor when ready to wire them. The migration is idempotent and only runs on saved legacy touchscreen configurations, not ordinary imports or the Super Mini build.

New direct JSON configurations are validated against the actual board profile. Super Mini files that use reserved touchscreen pins must be changed to virtual mappings or remapped to available hardware. Files fetched/exported from either board include `ioProfile`; `/api/profile` supplies the current pin capabilities to the web editor.

## WS2812 addressable RGB outputs

In Outputs, choose **WS2812 strip** or **Built-in RGB LED**. Configure data GPIO (strip only), pixel count, default color and on brightness. Example:

```json
{
  "version":1,
  "inputs":[],
  "outputs":[
    {"id":"boardLed","source":"builtinRgb","mode":"rgb","color":"#64e5bb","brightness":25},
    {"id":"strip","source":"ws2812","pin":5,"mode":"rgb","count":60,"color":"#ffffff","brightness":25}
  ]
}
```

GPIO5 above is a Super Mini example; use an available touchscreen GPIO such as 43 for that board. Built-in RGB always has one pixel and a fixed pin; it cannot also be assigned as a regular output or strip.

Limits are eight strips, 512 pixels per strip and 1024 total pixels, including the built-in pixel. The driver uses 800 kHz **GRB WS2812** signaling and one shared RMT transmitter. RGBW and other wire orders/protocols are not implemented. Configured strips start off. Runtime pixel colors are retained unscaled, so dimming or switching off/on cannot corrupt the original colors. Applying configuration restores configured default colors/brightness and leaves every strip off.

Serial commands (newline terminated):

```text
rgb:boardLed:255:0:0:25
rgb:strip:0:0:255:50
pixel:strip:0:255:255:255
pixel-status:strip:0
output:strip:off
output:strip:on
rgb-status
```

RGB values are integer 0–255; brightness is integer 0–100. `rgb:` sets every pixel and turns the output on when brightness is nonzero. Omitting brightness retains the current/remembered brightness. Brightness zero switches it off. `pixel:` changes one zero-based pixel, retains the strip brightness and other pixels, and turns the strip on. `output:` and legacy `light:` on/off restore the retained pattern. These are not PWM commands: `pwm:` rejects addressable outputs. Pixel writes are bounded and invalid values return errors.

`rgb-status` reports ID, availability, logical on/off, representative first-pixel RGB, current brightness (zero when off), pixel count and whether every pixel has the same color. `pixel-status:ID:index` reports the stored unscaled color of that pixel. A mixed strip's first-pixel color is not a summary of every pixel.

Web live controls expose color, brightness, Set strip and Set pixel; pixel index is zero-based. The touchscreen shows the color/brightness indicator with a brightness slider and a Color button that cycles six presets. Individual pixels remain controllable through the web/serial interface.

HTTP:

- `GET /api/rgb`: same RGB status array.
- `POST /api/rgb`: `{"id":"strip","red":255,"green":0,"blue":0,"brightness":25}`; brightness optional.
- `POST /api/pixel`: `{"id":"strip","index":0,"red":0,"green":255,"blue":0}`.
- `/api/events` includes an `rgb` status array.

Use a suitable external LED supply and common ground; do not power a strip through an ESP32 GPIO. Use appropriate signal-level conversion where required by the strip. One 512-pixel update takes roughly 15 ms on the wire; writes run only on commands/configuration, rather than continuously retransmitting unchanged frames. Software polling of fast physical controls may be delayed during a long strip transmission. Hardware PWM/servo output continues independently.

## Multi-position switches

Choose input type **selector** in the web editor. Define 2–16 positions with a display label and message for each. Select native GPIO, one enabled MCP23017 board, or Virtual. Each physical wired position consumes one pin; one position may be **Unwired / center-off**.

For ON–ON SPDT, connect common to GND and each throw to an input. For ON–OFF–ON, use the same two inputs and give the center position a null pin. For a three-throw switch with a separate common (often four terminals), use one input per throw. Check continuity to identify the actual common/contact arrangement: the number of terminals alone does not establish which switch in an assorted kit is ON–ON or center-off. DIP banks of independent switches should normally remain separate switch mappings.

Super Mini ON–OFF–ON example:

```json
{
  "version":1,
  "inputs":[{
    "id":"mode","type":"selector","source":"gpio",
    "pullup":true,"activeLow":true,"debounce":20,
    "positions":[
      {"label":"Left","pin":1,"message":"MODE_LEFT"},
      {"label":"Center","pin":null,"message":"MODE_CENTER"},
      {"label":"Right","pin":2,"message":"MODE_RIGHT"}
    ]
  }]
}
```

For touchscreen GPIO use 43/44 instead of 1/2, or use MCP23017 pins with `source:"mcp23017"` and `address:32`. Positions on a selector share its source/address/polarity/pullup. MCP inputs cannot use GPA7/GPB7. Virtual selectors need labels/messages but no pins. Duplicate contacts, multiple unwired positions, reserved pins and message limits are validated in firmware and the web editor.

The entire decoded position is debounced. No contacts active selects the configured unwired position; multiple contacts active are invalid and do not emit a position. A brief break-before-make transition does not emit center unless it lasts through the debounce period. Startup/reconnection establishes a baseline without sending an unsolicited message. Changes then send only the new position's message through the existing serial/HID action dispatcher. Labels are 1–24 bytes; messages use existing single-line 128-byte/action syntax.

```text
selector:mode:0
selector:mode:1
simulate:mode:position2
selector-status
```

Positions are zero-based. Serial/web/touch simulation uses the same dispatcher, respects pause and updates selector state. The web simulator has labeled position buttons and the touchscreen uses a labeled dropdown. `selector-status` and the `selectors` array in `/api/events` report selected index/label; `-1` means not yet selected/unknown. A virtual selector starts unselected. Physical position changes and simulated selections update the same UI.

A physical selector's contacts are not driven when a position is simulated. The next genuine physical change takes precedence. Use `source:"virtual"` for a selector with no attached hardware.

## Validation status

Both firmware targets compile. Native tests exercise RGB buffers and GRB pulse timing, 512-pixel transfers, transmitter routing and failures, selector decoding/debounce, touch pin reservations/shared I²C, migration, and both web/LVGL controls. The updated touchscreen firmware was flashed on 2026-12-14. Existing encoder settings and Dvorak layout survived migration; display/touch remained healthy with zero touch read failures while probing a missing MCP23017 on the shared bus. The user confirmed correct red/green/blue output from the physical built-in RGB LED. A temporary native GPIO0 BOOT-button mapping produced both press and release events on USB serial; the temporary mapping was removed after the test. Virtual selector commands reported the selected label correctly. External GPIO/expanders/long LED strips still require wiring-specific smoke tests.

### Sending larger serial configurations

The touchscreen can be busy flushing display data while USB CDC receives a large JSON command. For reliable file transfer over serial, send the configuration in approximately 64-byte chunks with a 10 ms pause between chunks, then a newline, or use the web JSON import. An unpaced multi-kilobyte write can overrun the current receive buffer and be rejected as invalid JSON. Short normal Unity control commands do not require this pacing. Invalid JSON does not replace the running/saved configuration.
