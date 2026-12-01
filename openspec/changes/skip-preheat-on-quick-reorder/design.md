# Design

## Context

`machineTask()`'s outer loop (`src/machine_task.cpp`) waits in `handleIdle()` for START, homes or opens the lid, then reads `g_params.preheatBypassTag` under `g_paramsMutex`. With bypass ON it sets `preheatingComplete = true`. Otherwise it runs `handlePreheatingSequence()`. Both paths then call `showPreheatingExit()` and enter the inner order loop.

Every exit from production (order finished, stop, fault, override that ends production) passes through the code right after `} // end INNER ORDER LOOP`, which already calls `clearCycleWindow()`. An order stopped during preheat never reaches the inner loop.

`localEnableTempCheck` is only refreshed by `refreshParams()`, which runs after preheat, so at order start it may be stale. The decision must read `g_params.enableTempCheck` directly.

## Goals / Non-Goals

**Goals:**
- Skip preheat when a new order starts within 5 minutes of the previous production ending and Temp Check is ON.
- Keep every other order's behavior unchanged.

**Non-Goals:**
- A menu setting for the window length.
- Measuring the pans before deciding to skip (the alternative "quick survey lap" depends on `faster-reliable-preheat`).
- A keep-warm IDLE state.

## Decisions

### D1: Pure helper `include/quick_reorder.h`
```cpp
namespace quick_reorder {
constexpr uint32_t WINDOW_MS = 5UL * 60UL * 1000UL;
inline bool shouldSkipPreheat(bool productionEnded, uint32_t productionEndMs,
                              uint32_t orderStartMs, bool tempCheckEnabled);
}
```
It returns `productionEnded && tempCheckEnabled && orderStartMs - productionEndMs <= WINDOW_MS`, using unsigned subtraction so it is safe across `millis()` wraparound. Unit-tested with Unity like the other helpers.
- **Accepted limit:** a gap longer than about 49.7 days aliases. That is practically impossible on this machine.

### D2: Record production end
Add `static bool productionEnded = false; static uint32_t productionEndMs = 0;`. Set them right after `} // end INNER ORDER LOOP`. Wall-clock `millis()` is used (not active time), because the pans cool in real time, including while paused or idle.

### D3: Decide at order start
- Take `orderStartMs = millis()` right after `handleIdle()` returns. That is when START was received, before lid homing or moving.
- Read `enableTempCheck` together with `preheatBypassTag` under the existing `g_paramsMutex` take.
- If bypass is OFF and `shouldSkipPreheat(...)` is true:
  - log `[PRE-HEAT] Quick reorder: <s> s since last production ended and Temp Check is ON; skipping the four-pan preheat sequence.`
  - set `preheatingComplete = true` and `productionIsPreheating = false`

  The existing `showPreheatingExit()` and production path then run unchanged, exactly as for bypass.
- If the window applies but Temp Check is OFF, log that preheat runs because Temp Check is OFF, so the operator can see why.

## Risks / Trade-offs

- **[Risk] Burners turned down after an order:** pans can cool within 5 minutes. → Temp Check (required for the skip) retries and then skips cold pans, so nothing is poured cold. Throughput drops until the pans reheat, so it fails safe.
- **[Risk] A stopped order with a fault** (for example a sensor fault) starts the window. → The fault must be cleared before a new order, and Temp Check still checks every pan.
- **[Conflict] `faster-reliable-preheat`** replaces the preheating requirement. → The second change to archive must carry the other's edit (noted in both proposals).

## Migration Plan

Firmware-only, with no EEPROM change. Roll back by reflashing.
