# agent-status

ESP32 + WS2812 LED strip status indicator. Receives color/count/brightness/mode commands over Bluetooth Serial (or plain Serial for testing) and animates a WS2812 strip with one of several effect presets.

## Hardware

- ESP32 dev board (e.g. ESP32-DevKitC V4)
- WS2812 / NeoPixel LED strip (5 pixels by default)
- DIN connected to GPIO5
- Strip powered from 5V / GND

## Build environments

| Env | Purpose | Bluetooth |
|-----|---------|-----------|
| `esp32dev` | Wokwi simulation, Serial-only testing | Disabled |
| `esp32dev-bt` | Real hardware | Enabled (`-DUSE_BLUETOOTH`) |

```bash
pio run -e esp32dev          # build for Wokwi
pio run -e esp32dev-bt       # build for hardware
pio run -e esp32dev-bt -t upload
```

> Wokwi's ESP32 simulator does not emulate Bluetooth. The default env (`esp32dev`) compiles without it so the firmware boots in Wokwi and accepts commands over Serial.

## Command protocol

Format: `RRGGBB|N[|B[|M]]`

| Field | Meaning | Range |
|-------|---------|-------|
| `RRGGBB` | RGB color in hex | `000000` – `FFFFFF` |
| `N` | Number of LEDs to light (0 = off) | `0` – `NUM_LEDS` |
| `B` | Master brightness (optional) | `0` – `255` |
| `M` | Effect mode (optional) | `0` – `2` (see below) |

Trailing fields are optional; defaults: `B=40`, `M=0`.

### Effect modes

| `M` | Name | Description |
|-----|------|-------------|
| 0 | Static | N LEDs steady color, smooth fade in/out on count change |
| 1 | Flow | Specified color flows left-to-right; per-LED VALUE follows a linear triangle wave (100% → 50% → 100%) with a phase offset, 3 s period |
| 2 | Blink | N LEDs blink together; VALUE eases 50% → 100% (ease-out) then 100% → 50% (ease-in), 1.5 s period |

### Examples

```
ff0000|5            5 red LEDs, static, default brightness
ff0000|5|200|0      5 red LEDs, static, brightness 200
00ff00|5|255|1      all green, flow effect
0000ff|3|150|2      3 blue LEDs, blink effect
ffff00|0            off
```

Replies on Serial: `OK rgb=RRGGBB n=N b=B m=M` or `ERR ...`.

## Testing in Wokwi

1. Open the project in VS Code with the [Wokwi extension](https://docs.wokwi.com/vscode/getting-started) installed.
2. Build the default env: `pio run -e esp32dev`.
3. Press `F1` → **Wokwi: Start Simulator**.
4. The serial panel opens as a terminal (`display: "terminal"` in `diagram.json`). Type a command and press Enter.

> If the serial panel does not accept input, ensure `diagram.json` has `"serialMonitor": { "display": "terminal" }` (already configured).

## Bluetooth (real hardware)

Build with `esp32dev-bt` and upload. The device advertises as `ESP32_WS2812`. Pair from a phone (e.g. with a generic BLE Serial Terminal app) and send the same command protocol.

## Configuration constants

Defined in `src/main.cpp`:

| Constant | Default | Description |
|----------|---------|-------------|
| `LED_PIN` | `5` | GPIO driving strip DIN |
| `NUM_LEDS` | `5` | Strip length (must match `diagram.json` `pixels` attr) |
| `BRIGHTNESS` | `40` | Default master brightness |
| `ANIM_INTERVAL_MS` | `20` | Render tick (≈50 FPS) |

## Files

- `src/main.cpp` — firmware: command parser + effect renderers
- `platformio.ini` — two build envs (Wokwi / hardware)
- `diagram.json` — Wokwi circuit (ESP32 + 5px strip, serial terminal)
- `wokwi.toml` — Wokwi VS Code config (firmware path)
