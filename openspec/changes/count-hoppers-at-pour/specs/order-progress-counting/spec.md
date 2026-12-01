# Spec Delta

## Purpose

Defines when a produced hopper counts toward an order, when the machine stops pouring, how an order finishes, and how progress is shown to the operator and the Raspberry Pi.

## ADDED Requirements

### Requirement: Count a hopper when its pour completes at Station 1
The system MUST increase the order's completed count by one when a pour at Station 1 completes and is accepted. Accepted means the existing pour validation accepted it, including an accepted unverified pour while the temperature check is disabled or the sensor is unavailable. A pour rejected by the temperature-drop check, a skipped pour, or a pour interrupted before it completes MUST NOT be counted. The count MUST NOT exceed the order target. The OLED progress line and the Pi telemetry `completed` value and percentage MUST report this count. Arrival of a hopper at Station 4 MUST NOT change the count.

#### Scenario: Accepted pour is counted immediately
- **WHEN** a pour at Station 1 completes and is accepted while the count is below the target
- **THEN** the count increases by one before the cook dwell begins
- **AND** the OLED and the next telemetry message show the new count

#### Scenario: Rejected or skipped pour is not counted
- **WHEN** the temperature-drop check rejects a pour, or the pour is skipped because the pan is outside the temperature window
- **THEN** the count is unchanged and a later cycle pours again

#### Scenario: Removal does not count again
- **WHEN** a counted hopper reaches Station 4
- **THEN** the count is unchanged

### Requirement: Stop pouring at the target and finish the hoppers already on the carousel
When the count reaches the order target, the system MUST NOT start another pour for that order. It MUST continue the normal production cycle without pouring (station move, lid, and full cook dwell; no temperature check, level check, batter feed, or spread) until every tracked hopper has reached Station 4. Only then MUST it sound the order-complete alert once (three 400 ms beeps with 200 ms gaps, distinct from the three short preheat-ready beeps), send `Completed` telemetry, stop, and clear the order. The OLED MUST show ORDER COMPLETE only after the order has ended. The progress percentage shown on the OLED and sent in telemetry MUST NOT reach 100% before the last hopper reaches Station 4: once the count equals the target while tracked hoppers remain on the carousel, it MUST show 99%, and it MUST show 100% only when the order is complete. The count itself (for example 15/15) is unaffected. Pause, stop, and fault handling MUST remain active during the finishing cycles.

#### Scenario: Exactly the target number is poured
- **WHEN** an order of 50 reaches a count of 50 at a Station 1 pour
- **THEN** no further pours occur for that order
- **AND** the carousel keeps cycling with full cook dwells until the 50th hopper reaches Station 4
- **AND** the machine then sounds three long beeps once, reports `Completed` 50/50, and ends the order

#### Scenario: Progress holds at 99% until the last hopper is removed
- **WHEN** an order of 15 has a count of 15 and tracked hoppers are still on Station 1, 2, or 3
- **THEN** the OLED and the telemetry show 99% with a count of 15/15
- **AND** they show 100% only when the last hopper reaches Station 4 and the order completes

#### Scenario: Banner waits for the finishing cycles
- **WHEN** the count has reached the target but tracked hoppers are still on Station 1, 2, or 3
- **THEN** the OLED does not yet show ORDER COMPLETE

### Requirement: Un-count in-flight hoppers when an override restart clears the queue
When hopper-making restarts after a maintenance or cleaning override and the system clears its in-flight station queue, it MUST subtract the number of counted hoppers that were still tracked in that queue from the count, without going below zero. It MUST log the adjustment, and continue pouring until the target is reached again. Plain pause and resume, without an override, MUST keep the queue and the count unchanged.

#### Scenario: Override restart with hoppers in flight
- **WHEN** maintenance interrupts hopper-making while two counted hoppers are tracked on the carousel, and the operator resumes with joystick UP
- **THEN** the count decreases by two and the queue is cleared
- **AND** the machine pours until the count reaches the target again

#### Scenario: Plain pause keeps progress
- **WHEN** the operator pauses and resumes without starting an override
- **THEN** the count and the tracked hoppers are unchanged
