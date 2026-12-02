# Tasks

## 1. Branch

- [x] 1.1 Create branch `feature/uart-protocol-json` from `baseline/working-fw-2026-12-01` with `git switch -c`. Verify that `git branch --show-current` prints the new branch, and that `openspec/changes/add-uart-protocol-json/` is still present as untracked files. Do not commit anything to the baseline branch.

## 2. Protocol File

- [x] 2.1 Create `protocol/uart_protocol.json` with the content in design.md Decision 6. Verify that `python -m json.tool protocol/uart_protocol.json` succeeds.
- [x] 2.2 Cross-check `fixed_by_firmware` against the firmware source, read only:
  - `UART_PORT`, `UART_TX_PIN`, `UART_RX_PIN`, `UART_BAUD_RATE`, and `UART_RX_BUFFER_SIZE` in `include/shared.h`
  - the 8N1, no-flow-control settings in `initialise_uart()` in `src/main.cpp`
  - the 20 ms read timeout in `uartReceiveTask()`
  - the 3000 ms repeat interval in `sendTelemetryToPi()` in `src/machine_task.cpp`

  Verify that every value matches, and fix the JSON, never the firmware, if one doesn't.
  - Done: UART1, GPIO17/18, 115200, 1024-byte buffer (reads up to 1023), 8N1 with no flow control, 20 ms read timeout and 3000 ms repeat all match. No JSON fix needed.
- [x] 2.3 Cross-check the message field names:
  - `PLACE_ORDER`'s `command`, `order_id`, `target`, and the `quantity` alias against `uartReceiveTask()`
  - the `telemetry` field names and order against all four telemetry format strings: `sendTelemetryToPi()`, `finishOrderIfComplete()`, the `PLACE_ORDER` handler, and the local order start in `src/display_task.cpp`

  Verify that the names, order, and `status` values (`PROCESSING`, `Completed`) match exactly, and that nothing in `not_supported_by_firmware` appears in the firmware source (`grep` for `SET_CONFIGURATION`, `delivered`, `machine_status`, and `"error"` in `src/`).
  - Done: `command`, `order_id`, `target` and the `quantity` alias match `uartReceiveTask()`. All four format strings use `type, order_id, status, completed, target, percentage, temp` in that order, with `PROCESSING`/`Completed`. A grep of `src/` for the unsupported items found nothing.
- [x] 2.4 Check the JSON against real firmware output. Extract every `[TX -> Pi ...]` line from `logs/*.log` (117 frames across 5 logs). Parse each line with Python's `json` module, and check that each frame has exactly the keys listed in `esp32_to_pi.telemetry.fields`, with matching types and with `status` in the `map`. Verify that all frames pass, and record the frame count and the result in this task's completion note.
  - Done: 117 frames from 5 logs parsed. 0 failures.
- [x] 2.5 Cross-check the Pi-owned values against the Pi app at `HopperMachine-RPI` commit `a51ccb8`, read only:
  - the `pi_link` key names and values (`port`, `read_timeout_seconds`, `reconnect_delay_seconds`) and `fixed_by_firmware.baudrate` against the `uart` section of `config/defaults.json`
  - `target` 1-99 and `slider_max` 20 against `app/order_rules.py`
  - `max_line_bytes` 8192 against `app/uart_transport.py`
  - the `status.map` values against the statuses `gui.py` writes to the database

  Render the `PLACE_ORDER` template with `order_id` 2147483647 and `target` 99, and verify that the line, including `\n`, is no longer than `max_packet_bytes`. Verify that `pi_storage.traffic_log.path` is under `/run` (RAM), and that both logs have a `max_bytes`. Also verify that every `{placeholder}` in `display.status_text` is either `order_number` (from the Pi's database) or a field name in `esp32_to_pi.telemetry.fields`. Record any Pi value that differs in the completion note. Do not edit the Pi repo.
  - Done: the worst-case `PLACE_ORDER` is 60 bytes (limit 119). The traffic log is under `/run`, and both logs have `max_bytes` 262144. The placeholders are `completed`, `order_number`, `percentage` and `target`, all allowed. The Pi values were checked against the copies of the `a51ccb8` files pasted in this session. No differences.
## 3. README

- [x] 3.1 Create `protocol/README.md` with:
  - the ownership table from design.md Decision 3: which sections only document the firmware and which are Pi-owned
  - "how to change a Pi setting": edit, bump `version`, copy to the Pi, restart the Pi app
  - the rule "if the firmware's UART code changes, update this file in the same commit"
  - a note that the ESP32 doesn't read this file
  - the ten-item "Pi counterpart" list from design.md, first item first
  - the "Platform notes" from design.md: power supply checks and protecting storage from power cuts

  Verify that the README names every top-level section in `uart_protocol.json`.

## 4. Verification and Commit

- [x] 4.1 Verify that no firmware file changed: `git diff --stat baseline/working-fw-2026-12-01 -- src include test platformio.ini` prints nothing. Run `openspec validate add-uart-protocol-json --strict` and resolve any failures in the change artifacts only.
- [x] 4.2 On `feature/uart-protocol-json`, stage only `protocol/` and `openspec/changes/add-uart-protocol-json/`, then commit. Verify that `git show --stat HEAD` lists only those paths. Push with `git push -u hoppermachine feature/uart-protocol-json`, and verify that `git ls-remote --heads hoppermachine` shows the branch.
