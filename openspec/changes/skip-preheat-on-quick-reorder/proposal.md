# Proposal

## Why

Every new order runs the full four-pan preheat, which took about 3 minutes from START on 2026-10-27. When the next order starts soon after the previous order's production, the pans are still hot, so that preheat only adds waiting time.

## What Changes

- **Quick-reorder window.** If a new order starts within **5 minutes** of the end of the previous order's production, the preheat sequence is skipped, as long as the per-cycle **Temp Check** setting is **ON**.
  - The previous production may have ended by finishing the order, by a stop, or by a fault.
  - Outside the window, or with Temp Check OFF, preheat runs exactly as before.
- **Safety.** With preheat skipped, the per-cycle temperature check still protects every pour: a cold pan (below `MIN_PAN_TEMP_C`) is retried and then skipped, and a hot pan is cooled within the cooldown budget. With Temp Check OFF nothing would catch a cooled pan, so the skip never applies.
- **No previous production.** After power-on, or when the previous order was stopped before production began (for example during preheat), the next order preheats normally.
- **Skipped preheat behaves like bypass.** The machine logs that preheat was skipped (time since the last production, Temp Check ON), shows the "Exiting PRE-HEATING" message, and starts normal production with its station-notch reference.
- **Unchanged:** the preheating bypass setting, the preheat sequence itself, and resume in place after an override.

## Capabilities

### New Capabilities

### Modified Capabilities
- `machine-pause-resume`: "Preheating is independent of per-cycle temperature checks" gains the quick-reorder exception to "every new order MUST begin a new preheat session". "Display preheating mode and exit" also shows the exit message for a quick-reorder skip.

## Impact

- **Code:**
  - `include/quick_reorder.h` (new): the pure decision helper and the 5-minute window constant.
  - `src/machine_task.cpp`: record when production ends; at order start, read Temp Check together with the bypass setting and apply the skip.
  - `test/test_quick_reorder/test_main.cpp` (new): tests for the helper.
- **Related active change:** `faster-reliable-preheat` replaces the requirement this change modifies. Whichever change is archived second must carry the quick-reorder exception, or the adaptive-hold rules, into the other's wording.
- **Operations:** the 5-minute window assumes the burners stay lit between orders. If the burners are turned down or off, pans can cool within 5 minutes; Temp Check then skips the cold pans' pours until they reheat.
