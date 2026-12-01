# Tasks

## 1. Stage Rules and Frame Writer

- [ ] 1.1 In `include/order_progress.h`, change the `inFlightCount` occupied check from `== 1` to `> 0`, and update the queue comment to say the slots hold hopper numbers (design.md Decision 1). Add test cases to `test/test_order_progress/test_main.cpp` that use hopper numbers greater than 1, such as `[3, 2, 1]` and `[0, 5, 4]`. Verify the existing tests and the new cases compile with `-Wall -Wextra`.
- [ ] 1.2 Create `include/hopper_status.h` with the following (design.md Decisions 3–4):
  - a `Stage` enum, plus `stageName()`
  - `stageOf(id, completed, queue, pourInProgress)`
  - `MAX_LISTED_HOPPERS = 100` and `TELEMETRY_FRAME_MAX`
  - `writeTelemetryFrame(...)`, which returns the frame length, or 0 if it doesn't fit

  Verify the header includes no Arduino or ESP-IDF headers, so it can be host-tested.
- [ ] 1.3 Add `test/test_hopper_status/test_main.cpp` covering:
  - the 5-hopper example from the spec: 1 cooking, 2 pouring, 3–5 pending
  - all pending at order start
  - all completed in the `Completed` frame
  - a rejected pour reverts to pending
  - a hopper poured and still at S1 during the dwell is pouring
  - S3 to S4 gives completed
  - after the override un-count, the reused numbers are pending
  - the frame is valid JSON with existing fields first and `hoppers` last
  - target 150 omits `hoppers`
  - too small a buffer returns 0

  Verify it compiles with `-Wall -Wextra`, and passes where a host compiler is allowed. Native `pio test` is blocked on this laptop by Device Guard, so run it on CI or another machine.

## 2. Machine Task

- [ ] 2.1 Add `bool pourInProgress` to `SharedData` in `include/shared.h`, with a comment. Update the `stationQueue` comment to say the slots hold hopper numbers. Zero `pourInProgress` everywhere the queue is reset: `main.cpp` (both places), `display_task.cpp`, `restartHopperMakingIfRequested()`, and `finishOrderIfComplete()`. Verify by grep that every `stationQueue[2] = 0` reset also clears `pourInProgress`.
- [ ] 2.2 In `handleSpreadMoving()`:
  - in both accepted branches, store `completedHoppers` (the new count) in `stationQueue[0]` instead of `1`, and update the `Queue [1, 0, 0]` log text
  - clear `pourInProgress` in the same critical section as the pour evaluation

  In `handleStationStopped()`, change the S4 check to `arrivingAtStation4 > 0`, and log the hopper number. Verify the rejected branch still leaves `stationQueue[0] = 0`.
- [ ] 2.3 In the order loop:
  - clear `pourInProgress` at STEP 1
  - set it under the mutex right before `handleRelaySequence()`, then call `sendTelemetryToPi()`

  In `restartHopperMakingIfRequested()`, call `sendTelemetryToPi()` after the queue is cleared. Verify the firmware builds.
- [ ] 2.4 Rework `sendTelemetryToPi()`:
  - build the frame with `hopper_status::writeTelemetryFrame` into a `static` buffer
  - add `stationQueue[0..2]` and `pourInProgress` to change detection
  - log once per order when the list is omitted
  - skip the send, with a log, if the writer returns 0

  Switch `finishOrderIfComplete()` to the same writer. Verify by grep that the frame format string `\"type\":\"telemetry\"` remains only in `hopper_status.h`.

## 3. Order Start Frames and UART

- [ ] 3.1 Switch the `PLACE_ORDER` frame in `src/main.cpp` and the local order-start frame in `src/display_task.cpp` to `writeTelemetryFrame`, each with its own `static` buffer, so both list every hopper as pending. Verify the firmware builds without new warnings.
- [ ] 3.2 In `initialise_uart()`, install the UART driver with a 4096-byte TX buffer instead of 0 (design.md Decision 6). Verify the firmware builds, and that `[UART Init] UART Driver initialized successfully` still prints at boot.

## 4. Verification

- [ ] 4.1 Build the ESP32-S3 firmware with `pio.exe run -e esp32-s3-devkitc-1`, then run `openspec validate add-hopper-stage-telemetry --strict`. Resolve any failures.
- [ ] 4.2 On hardware, under supervision with no batter, run a 5-hopper order with preheat bypass ON, and capture the `[TX -> Pi Live Progress]` lines on the serial monitor (`pio.exe` with `--upload-port COM7`). Verify:
  - the start frame lists 1–5 pending
  - hopper 1 shows pouring at pour start, then cooking after the next station move, and completed after it reaches S4
  - the final `Completed` frame lists 1–5 completed
  - every line parses as JSON, for example by pasting the lines into `python -m json.tool`
- [ ] 4.3 Confirm with the Pi software owner the largest line their UART reader accepts, and that it ignores or parses `hoppers`. Adjust `MAX_LISTED_HOPPERS` if needed. Record the answer in design.md Open Questions.
