# Spec Delta

## Purpose

Defines the UART contract between the ESP32-S3 machine controller and the Raspberry Pi Zero 2 W display, exactly as the current firmware implements it. It also defines the `uart_protocol.json` file that describes this contract, so the Pi software takes its link settings, message fields, limits, and display text from that file instead of from code.

## ADDED Requirements

### Requirement: UART link settings
The ESP32 and the Pi SHALL communicate over the ESP32's UART1, using GPIO17 as ESP32 TX (to Pi RX) and GPIO18 as ESP32 RX (from Pi TX), at 115200 baud, 8 data bits, no parity, 1 stop bit, and no flow control. Both sides use 3.3 V logic and a common ground. Every message SHALL be a single JSON object encoded as UTF-8 text and SHALL end with a single `\n`.

#### Scenario: Pi opens the link
- **WHEN** the Pi opens its serial port at 115200 8N1 with no flow control
- **THEN** it receives the ESP32's telemetry lines as complete JSON objects, each ending in `\n`

### Requirement: PLACE_ORDER command
The ESP32 SHALL accept the message `{"command":"PLACE_ORDER","order_id":<int>,"target":<int>}` from the Pi. The ESP32 SHALL also accept `quantity` in place of `target`. When `target` and `quantity` are both missing, the ESP32 SHALL use a target of 1. When `order_id` is missing, it SHALL use 0. The ESP32 SHALL ignore every other field. On receipt, the ESP32 SHALL reset the order counters to the new order, send an order-start telemetry frame, and start production.

The Pi MUST meet these conditions:
- `order_id` MUST be >= 1, because the ESP32 sends no live-progress telemetry for an order with id 0.
- `target` MUST be from 1 to the maximum in `uart_protocol.json` (99), because the ESP32 enforces no upper limit.
- `PLACE_ORDER` MUST be sent only when no order is running, because the ESP32 resets its counters on every `PLACE_ORDER`, even in the middle of an order.
- The packet MUST contain only `command`, `order_id`, and `target`, and MUST be shorter than 120 bytes including the `\n`. A longer packet can be split across two of the ESP32's 20 ms read windows, and then neither part is parsed. Leaving out the other fields also keeps customer data out of the ESP32's log.

#### Scenario: Pi places an order
- **WHEN** the machine is idle and the Pi sends `{"command":"PLACE_ORDER","order_id":77,"target":5}`
- **THEN** the ESP32 sends `{"type":"telemetry","order_id":77,"status":"PROCESSING","completed":0,"target":5,"percentage":0,"temp":0.0}` and starts the order

#### Scenario: Quantity alias
- **WHEN** the Pi sends `{"command":"PLACE_ORDER","order_id":78,"quantity":3}`
- **THEN** the ESP32 starts order 78 with a target of 3

#### Scenario: Extra fields are ignored
- **WHEN** the Pi sends `PLACE_ORDER` with additional fields such as `order_number` or `hopper_type`
- **THEN** the ESP32 starts the order using only `order_id` and `target`

### Requirement: Order start is confirmed or retried
After sending `PLACE_ORDER`, the Pi MUST wait for a telemetry frame with the same `order_id` and status `PROCESSING`. When none arrives within the start-reply timeout in `uart_protocol.json`, the Pi MUST resend the same `PLACE_ORDER` once. When the resend also gets no reply, the Pi MUST mark the order as failed and show the operator that the machine did not respond. A resend is safe, because a `PLACE_ORDER` that the ESP32 failed to parse left the machine idle.

#### Scenario: Lost order is retried
- **WHEN** the ESP32 fails to parse a `PLACE_ORDER` and sends no start frame within the timeout
- **THEN** the Pi sends the same `PLACE_ORDER` once more and the order starts

#### Scenario: No response
- **WHEN** neither the first nor the repeated `PLACE_ORDER` gets a start frame
- **THEN** the Pi marks the order as failed and does not show it as processing

### Requirement: Unrecognized input is ignored
The ESP32 SHALL silently ignore any received JSON object whose `command` is missing or is not `PLACE_ORDER`, including `SET_CONFIGURATION`. When the received bytes are not valid JSON, the ESP32 SHALL log a parse error on its USB log and SHALL NOT reply over UART. The ESP32 parses only the first JSON object in each 20 ms read window, so the Pi MUST leave the gap between commands set in `uart_protocol.json`. The Pi MUST NOT tell the operator that a configuration was applied to the machine, because the firmware does not apply `SET_CONFIGURATION`.

#### Scenario: Configuration command
- **WHEN** the Pi sends `{"command":"SET_CONFIGURATION","parameters":{"cooking_time":20}}`
- **THEN** the ESP32 does nothing, sends no reply, and keeps its own settings

### Requirement: Telemetry message format
The ESP32 SHALL send order progress as `{"type":"telemetry","order_id":<int>,"status":<string>,"completed":<int>,"target":<int>,"percentage":<int>,"temp":<float>}` followed by `\n`, with the fields in that order.
- `status` is `"PROCESSING"` or `"Completed"`, with exactly that capitalization.
- `completed` is the number of accepted pours in the order.
- `percentage` is 0 to 100. It stays at 99 until the order's last hopper reaches the removal station.
- `temp` is the last valid pan temperature in degrees C, with one decimal. It is `0.0` in the order-start frame of a Pi-placed order.

The ESP32 SHALL NOT send `delivered`, `machine_status`, or `error` messages. The Pi MUST treat an order as finished when `percentage` is 100.

#### Scenario: Progress frame
- **WHEN** order 77 has 2 of 5 hoppers poured and the pan reads 160 C
- **THEN** a telemetry frame reads `{"type":"telemetry","order_id":77,"status":"PROCESSING","completed":2,"target":5,"percentage":40,"temp":160.0}`

#### Scenario: Order finished
- **WHEN** the last hopper of order 77 reaches the removal station
- **THEN** a telemetry frame for order 77 has `percentage` 100, and the Pi shows order 77 as done

### Requirement: When telemetry is sent
The ESP32 SHALL send a telemetry frame at each of these moments:
- when an order starts, whether the Pi placed it or it was started from the machine's own menu
- after each carousel station stop and after each pour, when the progress, the completed count, or the machine state changed, or when at least 3 s have passed since the last frame
- once with status `"Completed"` and percentage 100 when the order finishes

The ESP32 SHALL NOT send telemetry periodically outside these moments, so no frames arrive during preheating, the cooking dwell, or a pause. When the machine's "Bypass Pi Display" setting is ON, the ESP32 SHALL NOT send the frames sent after station stops and pours, but SHALL still send the order-start and order-finish frames.

The Pi MUST meet these conditions:
- It MUST treat two consecutive `"Completed"` frames for the same order as one completion.
- It MUST accept telemetry for an order id it did not place, because orders can be started from the machine's own menu.
- It MUST NOT treat silence shorter than the no-telemetry time in `uart_protocol.json` as a lost link.
- It MUST NOT clear its "machine busy" state on a serial-port error alone, because the machine may still be running an order.

#### Scenario: Silence during cooking
- **WHEN** the machine is in a 20 s cooking dwell
- **THEN** no telemetry frame is sent until the next station stop, and the Pi still shows the order as processing

#### Scenario: Duplicate completion
- **WHEN** order 77 finishes
- **THEN** the Pi may receive more than one frame with `"status":"Completed"` for order 77, and it records order 77 as completed once

#### Scenario: Serial error during an order
- **WHEN** the Pi's serial port reports an error and reconnects while order 77 is running
- **THEN** the Pi keeps the machine marked busy and does not allow a new order until order 77 reports `percentage` 100 or the no-telemetry time passes

### Requirement: Protocol description file
The repository SHALL contain `protocol/uart_protocol.json`, which describes every value in this specification. It SHALL be valid JSON, and it SHALL hold a `version` that is changed whenever the file's content changes. It SHALL separate:
- values fixed by the firmware (`fixed_by_firmware`), which document the firmware and MUST equal its compiled-in values
- values owned by the Pi (`pi_link`, the Pi-enforced limits in `pi_to_esp32`, and `display`), which can be changed without any code change once the Pi software reads them from this file
- features the firmware does not support (`not_supported_by_firmware`)

The Pi-owned link settings SHALL use the same key names as the `uart` section of the Pi's `config/defaults.json`. A JSON edit SHALL NOT be relied on to change ESP32 behavior, because the ESP32 firmware does not read this file.

#### Scenario: File matches firmware
- **WHEN** the values in `fixed_by_firmware`, the `PLACE_ORDER` field names, and the `telemetry` field names are compared with the firmware source
- **THEN** every value and name is identical

#### Scenario: Pi-side setting changed by JSON only
- **WHEN** the maximum order size in `uart_protocol.json` is changed from 99 to 30 and the Pi software, once it reads this file, reloads it
- **THEN** the Pi rejects an order of 40 hoppers without any code change, and the ESP32 firmware is untouched

### Requirement: Matched hopper order commands
The Pi SHALL use only the order actions the firmware supports, as listed below. It SHALL NOT offer the operator any order action the firmware lacks.

| Action | Pi sends | ESP32 replies | Pi result |
|---|---|---|---|
| Place order | `PLACE_ORDER` with `order_id` and `target` only | start frame, `PROCESSING`, `completed` 0 | order `PROCESSING` |
| Progress | nothing | a frame after station stops and pours | screen updated |
| Finish | nothing | `Completed`, `percentage` 100, possibly twice | order `DONE`, once |
| No reply after retry | nothing more | none | order `FAILED` |
| Order started on the machine's own menu | nothing | frames with an `order_id` the Pi did not place | machine shown busy; no Pi order changed |

- **Not sent:** the hopper type, customer name, and order number stay in the Pi's database and are not sent.
- **Not offered:** cancel, pause, and resume are not offered from the Pi, because the firmware has no command for them.
- **Configuration:** values entered on the Pi's Configuration page are described to the operator as stored on the display only.

#### Scenario: Cancel is not offered
- **WHEN** an order is processing
- **THEN** the Pi shows no cancel or pause control for it

#### Scenario: Order type stays on the Pi
- **WHEN** the operator places an order for 10 Plain hoppers for a named customer
- **THEN** the UART packet contains only `command`, `order_id`, and `target`, and the name and type are stored only in the Pi's database

### Requirement: Minimal storage writes on the Pi
The Pi SHALL keep UART-related writes to persistent storage to a minimum:
- **Order records:** it SHALL commit an order to its database only when the order's status changes (created, started, finished, or failed). Live progress, counts, and temperature are kept in memory for the screen only.
- **Traffic log:** the UART traffic log, when enabled, SHALL be written to RAM-backed storage with a size limit set in `uart_protocol.json`.
- **Error log:** only errors SHALL be written to persistent storage, also with a size limit.
- **Storage failure:** when persistent storage becomes unavailable, the Pi SHALL keep receiving telemetry and updating the screen. The UART link SHALL NOT stop because a storage write failed.

#### Scenario: Writes per order
- **WHEN** a 10-hopper order runs from placement to completion without errors
- **THEN** the Pi commits that order to persistent storage no more than three times: created, started, and finished

#### Scenario: Storage disappears mid-order
- **WHEN** the Pi's data storage disconnects while an order is processing
- **THEN** the progress screen keeps updating from telemetry, the failed write is logged in memory, and the order's final status is written when storage is available again

### Requirement: Firmware unchanged
Adding the protocol description SHALL NOT modify any firmware source, header, test, or build configuration file. The firmware built after this change SHALL be identical in behavior to the baseline firmware on branch `baseline/working-fw-2026-12-01`.

#### Scenario: No firmware diff
- **WHEN** the change branch is compared with `baseline/working-fw-2026-12-01`
- **THEN** no file under `src/`, `include/`, `test/`, or `platformio.ini` differs
