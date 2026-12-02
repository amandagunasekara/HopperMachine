# Design

## Context

See proposal.md (Why) for motivation, and specs/pi-uart-protocol/spec.md for the contract. Here is the current state of both sides that shapes the approach. This change edits neither side.

**ESP32 firmware (this repo, read only):**
- **Link settings** are compile-time constants: `UART_PORT`, `UART_TX_PIN`, `UART_RX_PIN`, and `UART_BAUD_RATE` in `include/shared.h`. The driver is installed in `initialise_uart()` in `src/main.cpp`.
- **Receiving:** `uartReceiveTask()` in `src/main.cpp` reads up to 1023 bytes per 20 ms window, parses them with ArduinoJson v6, and handles only `PLACE_ORDER`.
  - With ESP-IDF's default receive thresholds, the driver hands bytes to the read call in batches of up to 120, or when the line goes idle.
  - A packet under 120 bytes therefore arrives in one batch. A longer one can be split across two read windows, and then both halves fail to parse.
- **Sending:** the telemetry frame is built with `snprintf` in four places:
  - `sendTelemetryToPi()` in `src/machine_task.cpp`, called after a station stop and after a pour
  - `finishOrderIfComplete()` in `src/machine_task.cpp`, for the Completed frame
  - the `PLACE_ORDER` handler in `src/main.cpp`, for the start frame with `temp` 0.0
  - the local order start in `src/display_task.cpp`, for the start frame with the real temperature

**Pi app (`HopperMachine-RPI` at commit `a51ccb8`, outside this repo):**
- **`config/defaults.json`** is already loaded by `gui.py`. Its `uart` section holds `port`, `baudrate`, `read_timeout_seconds`, and `reconnect_delay_seconds`.
- **`app/order_rules.py`** hard-codes `MIN_HOPPERS` 1, `MAX_HOPPERS` 99, and `SLIDER_MAX_HOPPERS` 20. Its docstring says the firmware applies the same limits, but the firmware applies none.
- **`app/uart_transport.py`:**
  - It sends `PLACE_ORDER` with `version`, `order_id`, `order_number`, `customer_name`, `hopper_type`, and `target`, which is about 140 bytes.
  - It sends `SET_CONFIGURATION`.
  - It reads lines, splitting on `\n`, with an 8192-byte buffer limit.
  - It marks an order done at `percentage` >= 100.
  - It clears `machine_busy` on any serial exception.
  - It has no timeout waiting for the start frame.
- **`gui.py`:**
  - It ignores telemetry for an order id it didn't place.
  - It ignores repeated completions.
  - The Configuration page sends plunge %, nozzle %, and cooking time (1-600 s) and reports "saved and sent".

## Goals / Non-Goals

**Goals:**
- One JSON file that describes the baseline wire contract exactly.
- A structure where every Pi-side value can be changed by editing JSON, so the Pi app never needs a code edit for those values once it reads the file.
- A clear marker on each value that the firmware fixes, and on each Pi feature the firmware doesn't support.

**Non-Goals:**
- Making the ESP32 read JSON. That would need new firmware code.
- Any change to the wire format: no CRC, no sequence numbers, no heartbeat, no new commands.
- Making `SET_CONFIGURATION` work. That needs firmware code.
- Editing the Pi app. That's done in `HopperMachine-RPI`; the needed changes are listed in "Pi counterpart" below.
- A JSON Schema file or a validator script. The contract is small enough to check by hand (tasks.md 2.x).

## Decisions

1. **File location: `protocol/uart_protocol.json` in this repo.**
   - The firmware defines the contract, so its reference copy sits next to the firmware and goes into the same commits. The Pi app ships a copy.
   - *Alternative:* keep the file only on the Pi. Rejected, because the firmware and the file could drift apart with no record of which firmware the file matches.

2. **One source for the Pi's link settings.**
   - `uart_protocol.json` uses the same key names as the `uart` section of `config/defaults.json`: `port`, `baudrate`, `read_timeout_seconds`, `reconnect_delay_seconds`.
   - Once the Pi app reads `uart_protocol.json`, the `uart` section in `defaults.json` is removed, so there's never a second copy to drift.
   - Units stay in seconds, as `defaults.json` already uses them.
   - `baudrate` sits under `fixed_by_firmware`, because the Pi must open the port at the firmware's rate.

   *Alternative:* add a `protocol` section to `defaults.json` instead of a new file. Rejected for now. `defaults.json` also holds the window size, the login, and monitoring settings, so the firmware repo would have to own an app settings file. A separate file keeps the contract versioned with the firmware.

3. **Split the file by who owns each value.**

   | Section | Owner | Editing it... |
   |---|---|---|
   | `fixed_by_firmware` | ESP32 firmware | documents only. The value must equal the firmware's. |
   | `pi_link` | Pi | changes Pi behavior; no code change |
   | `pi_storage` | Pi | changes what the Pi writes to storage, and where; no code change |
   | `pi_to_esp32.*.template` and field names | firmware | documents only |
   | `pi_to_esp32.*.fields` limits (`min`, `max`) and `max_packet_bytes` | Pi | changes what the Pi allows; no code change |
   | `esp32_to_pi.*.fields` names and types, `done_when` | firmware | documents only |
   | `esp32_to_pi.*.fields` `label`, `map` | Pi | changes the Pi display; no code change |
   | `not_supported_by_firmware` | firmware | documents only |
   | `display` | Pi | changes the Pi display text and the order form; no code change |

4. **Versioning.**
   - `schema` (integer) changes only when the *shape* of the file changes, which the Pi app needs to know.
   - `version` (semver string) changes on every content edit.
   - `matches_firmware` names the firmware baseline the file was checked against.

   The Pi app refuses a `schema` it doesn't know.

5. **Message templates use `{placeholder}` strings.**
   - For example, `"order_id": "{order_id}"`. The Pi substitutes typed values, so a placeholder becomes a JSON number, not a string.
   - The same mechanism drives `PLACE_ORDER` and the display text.
   - The `PLACE_ORDER` template lists only the three fields the firmware reads. Leaving out the rest keeps the packet at about 55 bytes, well under `max_packet_bytes`, and keeps the customer's name out of the ESP32's USB log and the Pi's `uart_traffic.log`.

6. **Content.**
   - Firmware values are taken from the baseline firmware.
   - Pi values are taken from the Pi app at `a51ccb8` where it has them: port, baudrate, timeouts, 1-99, slider 20, the 8192-byte line limit.
   - New Pi values are starting points: command gap, start-reply timeout, retries, no-telemetry time, text.
   - The `_comment` keys explain the file to readers; Pi code skips any key that starts with `_`.

   ```json
   {
     "file": "uart_protocol",
     "schema": 1,
     "version": "1.0.0",
     "matches_firmware": "baseline/working-fw-2026-12-01",

     "fixed_by_firmware": {
       "_comment": "Documents the ESP32 firmware. Editing these does NOT change the ESP32.",
       "esp32_uart": "UART1",
       "esp32_tx_gpio": 17,
       "esp32_rx_gpio": 18,
       "baudrate": 115200,
       "data_bits": 8,
       "parity": "none",
       "stop_bits": 1,
       "flow_control": "none",
       "encoding": "utf-8",
       "line_ending": "\n",
       "esp32_rx_window_ms": 20,
       "esp32_rx_max_bytes": 1023,
       "esp32_rx_batch_bytes": 120,
       "telemetry_repeat_min_ms": 3000
     },

     "pi_link": {
       "_comment": "Pi-owned. Change freely. Key names match config/defaults.json 'uart'.",
       "port": "/dev/serial0",
       "read_timeout_seconds": 0.1,
       "reconnect_delay_seconds": 2,
       "max_line_bytes": 8192,
       "command_gap_seconds": 0.1,
       "start_reply_timeout_seconds": 2,
       "start_retries": 1,
       "no_telemetry_seconds": 600,
       "unknown_fields": "ignore"
     },

     "pi_storage": {
       "_comment": "Pi-owned. Keeps storage writes minimal.",
       "db_write_on": "status_change",
       "traffic_log": { "enabled": true, "path": "/run/hopper/uart_traffic.log", "max_bytes": 262144, "backups": 1 },
       "error_log":   { "path": "logs/uart_errors.log", "max_bytes": 262144, "backups": 1 }
     },

     "pi_to_esp32": {
       "PLACE_ORDER": {
         "template": { "command": "PLACE_ORDER", "order_id": "{order_id}", "target": "{target}" },
         "fields": {
           "order_id": { "type": "int", "min": 1, "max": 2147483647, "_comment": "0 = no live telemetry (firmware)" },
           "target":   { "type": "int", "min": 1, "max": 99, "_comment": "Pi-enforced; firmware has no limit" }
         },
         "max_packet_bytes": 119,
         "send_only_when": "idle",
         "expect_reply": { "type": "telemetry", "status": "PROCESSING", "same_order_id": true }
       }
     },

     "esp32_to_pi": {
       "telemetry": {
         "match": { "type": "telemetry" },
         "fields": {
           "order_id":   { "type": "int",    "label": "Order" },
           "status":     { "type": "string", "map": { "PROCESSING": "PROCESSING", "Completed": "DONE" } },
           "completed":  { "type": "int",    "label": "Hoppers poured" },
           "target":     { "type": "int",    "label": "Order size" },
           "percentage": { "type": "int",    "min": 0, "max": 100, "label": "Progress" },
           "temp":       { "type": "float",  "unit": "C", "decimals": 1, "zero_means": "not measured", "label": "Pan temp" }
         },
         "done_when": { "field": "percentage", "equals": 100 },
         "completed_may_repeat": true,
         "may_report_unknown_order_id": true
       }
     },

     "not_supported_by_firmware": {
       "_comment": "The Pi app has code for these, but the firmware ignores or never sends them.",
       "commands": ["SET_CONFIGURATION"],
       "message_types": ["machine_status", "error"],
       "telemetry_fields": ["delivered"]
     },

     "display": {
       "order_form": { "slider_max": 20 },
       "status_text": {
         "processing": "Order {order_number}: {completed}/{target} ({percentage}%)",
         "done":       "Order {order_number} - Completed",
         "collect":    "Your order is ready",
         "no_reply":   "The machine did not respond. Order not started.",
         "no_telemetry": "Waiting for machine..."
       }
     }
   }
   ```

   - `no_telemetry_seconds` is long (10 min) on purpose. The firmware sends nothing during preheat, the cooking dwell, or a pause, so a short timeout would raise false alarms.
   - `status.map` uses the Pi's existing database status names: `PROCESSING` and `DONE`.
   - `{order_number}` in the text comes from the Pi's own database (`HM-000012`). The firmware knows only `order_id`.

7. **`protocol/README.md`** contains:
   - the ownership table from Decision 3
   - "how to change a Pi setting": edit, bump `version`, copy the file to the Pi, restart the Pi app
   - the rule "if the firmware's UART code changes, update `fixed_by_firmware`, the field names, and `not_supported_by_firmware` in the same commit"
   - the "Pi counterpart" list below

8. **Git flow.**

   ```
   baseline/working-fw-2026-12-01  (untouched)
           \
            feature/uart-protocol-json  --> protocol/* + this change's artifacts --> push to hoppermachine
   ```

   The change artifacts currently sit uncommitted on the baseline branch, so they move to the feature branch when it's created. Nothing is committed to the baseline branch.

## Pi counterpart (in `HopperMachine-RPI`, not in this change)

This is a one-time change to the Pi app. After it, every Pi-side value in this file can be changed by editing JSON only. The `MachineInterface` methods (`send_order`, `send_configuration`, `is_busy`, `close`) stay unchanged, so `gui.py` keeps working with both the UART transport and the simulator.

1. Load `uart_protocol.json` at startup, refuse an unknown `schema`, and take the port, baudrate, and timeouts from it. Remove the `uart` section from `defaults.json`.
2. Build `PLACE_ORDER` from `template`, and refuse to send it if it exceeds `max_packet_bytes`.
3. Wait `start_reply_timeout_seconds` for the start frame, and resend up to `start_retries` times. `send_order()` has already returned `True` by then, because it only queues the packet. So a final timeout is reported afterwards, through the existing `machine_error` event with the `order_id` and the `no_reply` text. `gui._process_machine_error` must then mark that order `FAILED` in the database; today only `_order_failed` does that, and only for failures that happen while `send_order()` runs.
4. Keep `machine_busy` set across serial errors. Clear it only on `done_when`, or after `no_telemetry_seconds`.
5. Read `MIN_HOPPERS`, `MAX_HOPPERS`, and `SLIDER_MAX_HOPPERS` from `pi_to_esp32.PLACE_ORDER.fields.target` and `display.order_form` instead of `order_rules.py`. Fix that file's docstring, because the firmware doesn't apply the limits.
6. Configuration page: stop saying "saved and sent" to the machine. Label the values "stored on this display only" until firmware support exists.
7. Replace the default `admin` / `admin` login in `defaults.json`, and keep real credentials out of git.
8. Make `MockController` behave like the firmware. Today it sends `order_status` events with `progress` and invented stages, and finishes in about 13 s, so simulation and `--preview` never test the telemetry path the real ESP32 uses. Instead, it emits the same `telemetry` frames, built from `esp32_to_pi.telemetry` in `uart_protocol.json`, and passes them through the same parsing as `UARTTransport`:
   - a start frame with `temp` 0.0
   - progress frames that hold at 99 % until the last hopper reaches removal
   - one or two `Completed` frames at 100 %
   - gaps with no frames, to mimic preheat and cooking

   Its `send_configuration()` no longer reports "Configuration accepted". With that in place, `gui._process_order_status` can be removed.
9. **Minimal storage writes (`pi_storage`).** Today every telemetry frame does two things: it writes 2 lines to an unbounded `uart_traffic.log`, and it commits `UPDATE orders` plus `INSERT order_events` through a new SQLite connection. At about 2 frames per 20 s cycle, that's about 3,600 synced commits and about 1.3 MB of log in a 10-hour day. Instead:
   - `gui._process_telemetry` writes to the database only when the order's status changes, which is about 3 commits per order. Progress stays in memory.
   - Use one long-lived SQLite connection with `PRAGMA synchronous=NORMAL` in WAL mode.
   - Write the traffic log with a size-limited `RotatingFileHandler` at `traffic_log.path` under `/run`, which is RAM. Write only errors to `error_log`.
   - Catch storage errors without stopping the UART worker or the screen. Keep the pending final status in memory, and write it when storage returns.
10. **Order actions match the firmware.**
    - Don't send `hopper_type`, `customer_name`, or `order_number`.
    - Don't offer cancel or pause.
    - Change the collect-screen heading to `display.status_text.collect`. With the current firmware, 100 % arrives only after the last hopper reaches removal, so "Collect last few hoppers" no longer fits.
    - Fix the stale comment in `ProgressPage.show_collect`.

## Platform notes (outside both repos)

The external storage on the Pi corrupts after power-off and disconnects while running. Fewer writes (item 9) reduce the damage but don't remove the cause:
- **Disconnects while running** usually come from voltage dips:
  - the Pi sharing a 5 V rail with the steppers or relays
  - a supply under 5 V / 2.5 A
  - USB storage drawing current through the Zero's micro-USB port

  Check `vcgencmd get_throttled` (anything other than `0x0` means under-voltage) and `dmesg` for `under-voltage`, `usb ... disconnect`, `mmc`, and `I/O error`. Fixes: a dedicated, filtered 5 V supply for the Pi, and a powered hub or separate supply for USB storage.
- **Corruption after power-off** comes from the E-stop or the main switch cutting the Pi mid-write. Fixes:
  - a UPS or supercapacitor HAT that signals power loss so the Pi can shut down cleanly
  - Raspberry Pi OS's read-only overlay root file system, with only a small data partition writable
  - `journald` set to volatile storage
  - high-endurance or industrial storage media

## Risks / Trade-offs

- [Someone edits `fixed_by_firmware.baudrate` and expects the ESP32 to follow.] → The `_comment` in that section and the README state that editing has no effect on the ESP32. The Pi opens the port using this value, so a wrong edit shows up immediately as no telemetry.
- [The firmware's UART code changes later, for example when `add-hopper-stage-telemetry` is applied, and the JSON goes stale.] → The README rule says to update the JSON in the same commit. `matches_firmware` records the baseline it was checked against.
- [Until the Pi counterpart lands, the Pi app keeps sending its 140-byte packet and can lose orders.] → The README lists the counterpart first. Until then, an order stuck at 0% is the symptom, and placing it again is the workaround.
- [The 120-byte batch figure comes from ESP-IDF's default driver thresholds, not from a bench measurement.] → Tasks 2.5 and 4.2 are host-side checks; a bench check of a 55-byte packet belongs to the Pi counterpart's testing. The 119-byte limit leaves the current 55-byte packet with a wide margin either way.
- [Order id collision: a local order and a Pi order can get the same id.] → This is documented by `may_report_unknown_order_id`. The Pi already ignores telemetry for an id it didn't place. Firmware-side de-duplication is out of scope.
- [No integrity check on the wire.] → Accepted for the prototype. A CRC or framing change needs firmware code and a separate change.

## Migration Plan

This adds new files only, so there's no deployment step for the ESP32. To roll back, delete the `protocol/` folder or drop the feature branch. The baseline branch stays untouched either way. On the Pi, the file has no effect until the Pi counterpart is merged.
