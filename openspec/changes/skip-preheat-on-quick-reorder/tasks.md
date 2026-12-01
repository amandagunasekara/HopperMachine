# Tasks

## 1. Decision helper

- [x] 1.1 Add `include/quick_reorder.h` with `WINDOW_MS` (5 min) and `shouldSkipPreheat()` (design D1). Verify the firmware builds.
- [x] 1.2 Add `test/test_quick_reorder/test_main.cpp` (Unity, same style as `test_cycle_countdown`). Cover: no production yet → false; 3 min with Temp Check ON → true; exactly 5:00 → true; 5:00.001 → false; Temp Check OFF → false; `millis()` wraparound inside the window → true. Verify with `g++ -std=c++17 -Wall -Wextra -fsyntax-only`. Running the suite needs CI or a machine where native tests can build.

## 2. Order start

- [x] 2.1 Record `productionEnded` / `productionEndMs` right after the inner order loop exits (design D2). Verify by code review that finishing, stopping and faulting production all pass through that point, and that an order stopped during preheat does not.
- [x] 2.2 At order start, take `orderStartMs` after `handleIdle()` and read `enableTempCheck` with the bypass tag. When bypass is OFF and the helper says skip, log the quick-reorder skip and continue as bypass does. When the window applies but Temp Check is OFF, log why preheat runs (design D3). Verify the firmware builds.

## 3. Verification

- [x] 3.1 Build the ESP32-S3 firmware and run `openspec validate skip-preheat-on-quick-reorder --strict`. Verify both pass.
- [ ] 3.2 On hardware with Temp Check ON:
  - finish an order and start the next within 5 minutes → confirm the quick-reorder log line, the exit message, and production starting without preheat
  - wait more than 5 minutes → preheat runs
  - stop an order mid-production and restart within 5 minutes → skip
  - set Temp Check OFF and reorder within 5 minutes → preheat runs, with the reason logged
  - power-cycle → the first order preheats
