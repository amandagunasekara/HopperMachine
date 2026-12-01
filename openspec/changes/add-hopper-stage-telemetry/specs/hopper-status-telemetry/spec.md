# Spec Delta

## Purpose

Defines the per-hopper stage list that the ESP32 sends to the Raspberry Pi in telemetry, so the Pi can show live progress for each hopper in an ongoing order.

## ADDED Requirements

### Requirement: Telemetry lists the stage of every hopper in the order
Every telemetry frame the system sends to the Raspberry Pi for an active order MUST include a `hoppers` array. This covers the order-start frame, `PROCESSING` frames, and the `Completed` frame. The array MUST contain exactly one entry per hopper, numbered 1 to the order target, in ascending order. Each entry MUST be a JSON object `{"id":<number>,"stage":"<stage>"}`, and `stage` MUST be one of `pending`, `pouring`, `cooking`, or `completed`. The existing fields `type`, `order_id`, `status`, `completed`, `target`, `percentage`, and `temp` MUST keep their names and meanings, and each frame MUST remain one newline-terminated line.

#### Scenario: Order start lists every hopper as pending
- **WHEN** a 5-hopper order is placed
- **THEN** the order-start telemetry frame contains `hoppers` with ids 1 to 5, all `pending`

#### Scenario: Mixed stages in a 5-hopper order
- **WHEN** in a 5-hopper order, hopper 1 is at a burner station, hopper 2 is being poured at Station 1, and no other hopper has been poured
- **THEN** the next telemetry frame reports hopper 1 `cooking`, hopper 2 `pouring`, and hoppers 3, 4, and 5 `pending`

#### Scenario: Existing fields are unchanged
- **WHEN** any telemetry frame is sent
- **THEN** it still contains `type`, `order_id`, `status`, `completed`, `target`, `percentage`, and `temp` with their existing meanings
- **AND** `hoppers` appears in addition to them

### Requirement: Hopper numbering follows pour order
Hopper N MUST be the hopper whose pour is the N-th accepted pour of the order, so hopper numbers match the order's completed count. A pour attempt that is rejected or interrupted MUST NOT use up a hopper number. When an override restart un-counts hoppers that were in flight, their numbers MUST be reused by the next accepted pours.

#### Scenario: Rejected pour does not use a number
- **WHEN** hopper 2's pour is rejected by the temperature-drop check
- **THEN** hopper 2 is reported `pending` again
- **AND** the next accepted pour is hopper 2

#### Scenario: Override restart reuses numbers
- **WHEN** hoppers 3 and 4 are in flight and an override restart un-counts them
- **THEN** hoppers 3 and 4 are reported `pending`
- **AND** the next two accepted pours are reported as hoppers 3 and 4

### Requirement: Stage definitions
The system MUST report each hopper's stage as follows:
- `pouring`: from the start of its batter feed at Station 1 until the carousel moves it off Station 1, including the rest of that cycle's cook dwell while it stays at Station 1.
- `cooking`: while it is at Station 2 (Burner 1) or Station 3 (Burner 2).
- `completed`: from the moment it reaches Station 4 (removal) until the end of the order. The system cannot detect when the operator physically removes it, so it stays `completed`.
- `pending`: in every other case, that is, its pour has not started, or its pour attempt was rejected or interrupted.

During the finishing cycles after the target is poured, hoppers still on the carousel MUST keep reporting `pouring` or `cooking` until they reach Station 4.

#### Scenario: Hopper moves from pouring to cooking
- **WHEN** hopper 2 was poured at Station 1 and the carousel moves it to Station 2
- **THEN** the telemetry frame sent at that station stop reports hopper 2 `cooking`

#### Scenario: Hopper reaches removal
- **WHEN** hopper 1 moves from Station 3 to Station 4
- **THEN** the telemetry frame sent at that station stop reports hopper 1 `completed`
- **AND** later frames in the same order keep reporting hopper 1 `completed`

#### Scenario: Completed frame
- **WHEN** the order finishes and the `Completed` frame is sent
- **THEN** every hopper in `hoppers` is reported `completed`

### Requirement: Telemetry is sent when any hopper changes stage
The system MUST send a telemetry frame to the Pi whenever any hopper's stage changes, even when `completed`, `percentage`, and the machine state are unchanged. This MUST include the start of a pour (`pending` → `pouring`), a rejected pour (`pouring` → `pending`), a station move (`pouring` → `cooking`, `cooking` → `completed`), and an override restart that resets in-flight hoppers. When the Pi display bypass is active, this MUST NOT send telemetry, as today.

#### Scenario: Pour start is reported
- **WHEN** the batter feed for the next hopper starts at Station 1
- **THEN** a telemetry frame reporting that hopper `pouring` is sent before the spread finishes

### Requirement: Bounded telemetry frame size
For orders whose target is at most 100 hoppers, the system MUST include the full `hoppers` array. For larger targets, the system MUST omit the `hoppers` field, still send the remaining fields unchanged, and log that the per-hopper list was omitted. A frame MUST NEVER be sent truncated or as invalid JSON.

#### Scenario: Large order omits the list
- **WHEN** an order with a target of 150 hoppers is running
- **THEN** telemetry frames contain the existing fields without `hoppers`
- **AND** every frame is valid JSON
