# Proposal

## Why

The ESP32-S3 and the Raspberry Pi Zero 2 W already talk over UART, but the message format is written down nowhere except inside the code on each side. The two sides have drifted apart. The Pi app (`HopperMachine-RPI`, `app/uart_transport.py` at commit `a51ccb8`) does the following:
- It sends `SET_CONFIGURATION`, which the firmware ignores, while the GUI tells the operator "Configuration saved and sent."
- It sends `PLACE_ORDER` packets of about 140 bytes with fields the firmware never reads, including the customer's name. Packets that long can be split by the ESP32's 20 ms read windows and silently lost.
- It expects `delivered`, `machine_status`, and `error` messages that the firmware never sends.

One file that states exactly what the ESP32 sends and accepts fixes the drift. With it, Pi-side settings such as the port, timeouts, order limits, labels, and display text can be changed by editing JSON, not code.

The current firmware is the verified, working baseline (branch `baseline/working-fw-2026-12-01`). This change MUST NOT modify any firmware source file.

## What Changes

- Add `protocol/uart_protocol.json`, a single JSON file that describes the current ESP32 <-> Pi UART contract:
  - `fixed_by_firmware`: link settings compiled into the firmware: UART1, GPIO17/18, 115200 8N1, no flow control, `\n` line ending. These values only document the firmware. Editing them changes nothing on the ESP32 and breaks the link if the Pi uses them.
  - `pi_link`: Pi-side link settings, using the same key names as the `uart` section of the Pi's existing `config/defaults.json` (`port`, `read_timeout_seconds`, `reconnect_delay_seconds`), plus gap between commands, start-reply timeout, and retry count.
  - `pi_to_esp32`: the one command the firmware accepts, `PLACE_ORDER`, with only the three fields it reads, a packet size limit under 120 bytes, the order limits 1-99 (matching the Pi's `order_rules.py`), and the rule to send it only when the machine is idle.
  - `esp32_to_pi`: the one message the firmware sends, `telemetry`, with each field's type, unit, and meaning, when it is sent, and the completion rule (`percentage` 100).
  - `pi_storage`: what the Pi writes to persistent storage, and where. The database is written only on order status changes, the traffic log lives in RAM with a size limit, and only errors go to persistent storage. This addresses the Pi's external storage corrupting after power-off and disconnecting while running.
  - `not_supported_by_firmware`: the Pi features the firmware ignores or never sends (`SET_CONFIGURATION`, `delivered`, `machine_status`, `error`), so nobody relies on them.
  - `display`: Pi display text and the order form's slider limit.
- Add `protocol/README.md`, which says which sections the Pi can change freely and which only document the firmware.
- Commit both files, with this change's OpenSpec artifacts, on a new branch `feature/uart-protocol-json` created from `baseline/working-fw-2026-12-01`, and push it to the `hoppermachine` remote.
- **No firmware change.** `src/`, `include/`, `test/`, and `platformio.ini` stay byte-for-byte identical to the baseline.

### What this does and does not make "JSON-only"

| Change you want | JSON edit only? |
|---|---|
| Pi port, timeouts, link-lost time, gap between commands | Yes, once the Pi app reads `uart_protocol.json` |
| Maximum order size, field labels, status text, display messages | Yes, once the Pi app reads it |
| Anything the ESP32 sends or accepts: new field, new command, baud rate, CRC, pause from Pi | **No.** Needs firmware code, which is out of scope here |

The ESP32 firmware does not read any JSON file and this change does not add that. Making ESP32 behavior JSON-driven would need new firmware code, which would be a separate change if wanted later.

## Capabilities

### New Capabilities

- `pi-uart-protocol`: the ESP32 <-> Pi UART contract as the current firmware implements it, and the `uart_protocol.json` file that describes it. Covers the link settings, `PLACE_ORDER`, the `telemetry` message, when telemetry is sent, and the rule that the JSON file must match the firmware.

### Modified Capabilities

None. No firmware behavior changes.

## Impact

- **New files:** `protocol/uart_protocol.json`, `protocol/README.md`.
- **Firmware:** none. No source, header, test, or build-config change.
- **Raspberry Pi software:** outside this repo (`HopperMachine-RPI`). It already loads `config/defaults.json`, but the message fields, limits (`order_rules.py`), and completion rule are hard-coded in Python. To get JSON-only changes, the Pi app needs one change in its own repo to load `uart_protocol.json` and take every Pi-side value from it (design.md, "Pi counterpart"). Until then, the file is the agreed contract. The Pi keeps a copy of the file, and this repo holds the reference copy that matches the firmware.
- **Pi Configuration page:** its `SET_CONFIGURATION` has no effect on the machine today. This change documents that; fixing it needs firmware code, which is out of scope.
- **Git:** new branch `feature/uart-protocol-json` on `github.com/amandagunasekara/HopperMachine`. The baseline branch stays unchanged.
- **In-flight changes:** `add-hopper-stage-telemetry` would change the telemetry format. If it is ever applied, `uart_protocol.json` must be updated in the same change. Until then, the JSON describes the baseline format.
