# Tasks

## 1. Preheat Cooling

- [ ] 1.1 Set `PREHEAT_COOL_TEMP_C` to `145.0f` in `include/preheat_control.h`, and update `test_preheat_cooling_limit_is_140` to a 145 test. Verify the test file compiles with `-Wall -Wextra` and the firmware builds.

## 2. Lid Homing Overlap

- [ ] 2.1 Implement the step-driven `LidHomingRun` (design.md Decision 2) with the same backoff, seek, 12 s timeout and 200 ms settles as `performHomingAndStandby()`, plus `carouselMayStart()` (2 s of active time and either the switch engaged at start or ≥ 2,550 steps of upward travel). Add the constant `LID_CLEARANCE_STEPS = 2550`. Verify the firmware builds.
- [ ] 2.2 Add `serviceLidHoming()`, and call it in the motion and stationary-debounce loops of `findFreshStationNotch()` and in the `handleStationMoving()` loop. It must do nothing when no homing run is active. Verify by grep that every carousel `stepper.run()` loop used at order start services the lid.
- [ ] 2.3 In the order-start path, when `lidIsHomed` is false:
  - begin homing and step it until `carouselMayStart()`
  - run the first carousel movement (the preheat notch search, or the bypass production move)
  - finish homing before the first dwell or lid close
  - on a fault or stop, stop both axes and leave `lidIsHomed` false

  Log `[Lid Homing] Carousel released after X ms (lid +N steps)`. Verify the firmware builds and that later orders keep their current order of steps.

## 3. Verification

- [ ] 3.1 Run the native test suite on CI or an allowed machine, build the ESP32-S3 firmware, and run `openspec validate faster-preheat-start --strict`.
- [ ] 3.2 On hardware, supervised with no batter, capture the serial log and verify:
  - with the lid **fully down** at power-on, the carousel starts only after the lid has risen at least 2,550 steps, and nothing touches
  - with the lid at the top, the carousel starts at about 2 s
  - preheat cooling switches on above 145°C
  - time from START to `Exiting PRE-HEATING` on a cold first order, compared with order #117 (about 2:07 plus about 9 s of homing)
