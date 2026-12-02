# UART protocol: ESP32-S3 <-> Raspberry Pi

`uart_protocol.json` describes the UART link between the ESP32-S3 machine controller and the Raspberry Pi Zero 2 W display, exactly as the firmware on `baseline/working-fw-2026-12-01` implements it.

**The ESP32 does not read this file.** Only the Pi app reads it, once the Pi counterpart below is in place. Editing a firmware-owned value changes nothing on the machine.

## Who owns each section

| Section | Owner | Editing it... |
|---|---|---|
| `fixed_by_firmware` | ESP32 firmware | documents only. Each value must equal the firmware's. |
| `pi_link` | Pi | changes Pi behavior; no code change |
| `pi_storage` | Pi | changes what the Pi writes to storage, and where; no code change |
| `pi_to_esp32.*.template` and field names | firmware | documents only |
| `pi_to_esp32.*.fields` limits (`min`, `max`) and `max_packet_bytes` | Pi | changes what the Pi allows; no code change |
| `esp32_to_pi.*.fields` names and types, `done_when` | firmware | documents only |
| `esp32_to_pi.*.fields` `label`, `map` | Pi | changes the Pi display; no code change |
| `not_supported_by_firmware` | firmware | documents only |
| `display` | Pi | changes the Pi display text and the order form; no code change |

Top-level keys `file`, `schema`, `version` and `matches_firmware` identify the file:
- `schema` changes only when the file's structure changes.
- `version` changes on every edit.
- `matches_firmware` names the firmware the file was checked against.

Keys that start with `_` are comments, and the Pi app skips them.

## How to change a Pi setting

1. Edit the value in a Pi-owned section.
2. Bump `version`: patch for a value change, minor for a new key.
3. Copy the file to the Pi.
4. Restart the Pi app.

## Rule for firmware changes

If the firmware's UART code changes, update `fixed_by_firmware`, the message field names, and `not_supported_by_firmware` **in the same commit**, then update `matches_firmware`.

## Pi counterpart (in `HopperMachine-RPI`, do item 1 first)

1. Load `uart_protocol.json` at startup and refuse an unknown `schema`. Take the port, baudrate and timeouts from it. Remove the `uart` section from `config/defaults.json`.
2. Build `PLACE_ORDER` from `template`, and refuse to send it if it exceeds `max_packet_bytes`.
3. Wait `start_reply_timeout_seconds` for the start frame, and resend up to `start_retries` times. If there's still no reply, report it through `machine_error` with the `no_reply` text, and mark the order `FAILED`.
4. Keep `machine_busy` set across serial errors. Clear it only on `done_when`, or after `no_telemetry_seconds`.
5. Read the order limits and the slider maximum from this file instead of `order_rules.py`.
6. Configuration page: label the values "stored on this display only". The firmware ignores `SET_CONFIGURATION`.
7. Replace the default `admin` / `admin` login, and keep real credentials out of git.
8. Make `MockController` send the same `telemetry` frames as the firmware, including the silent gaps and the hold at 99 %.
9. Minimal storage writes (`pi_storage`):
   - write to the database only when an order's status changes
   - use one SQLite connection in WAL mode with `synchronous=NORMAL`
   - keep the traffic log in RAM under `/run`, with a size limit
   - write only errors to persistent storage
   - don't let a storage error stop the UART link
10. Order actions match the firmware:
    - send only `command`, `order_id` and `target`
    - no cancel or pause
    - use `display.status_text.collect` on the collect screen

## Platform notes

**Storage disconnects while running** usually mean voltage dips.
- Check `vcgencmd get_throttled`. Anything other than `0x0` means under-voltage.
- Check `dmesg` for under-voltage, USB disconnect, `mmc` and I/O errors.
- Give the Pi its own filtered 5 V supply, at least 2.5 A, not shared with the motors or relays.
- Power USB storage from a powered hub.

**Corruption after power-off** comes from the E-stop or the main switch cutting power while the Pi is writing.
- Use a UPS or supercapacitor HAT so the Pi can shut down cleanly.
- Use Raspberry Pi OS's read-only overlay file system, with only a small writable data partition.
- Set journald to volatile storage.
- Use high-endurance storage media.
