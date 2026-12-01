#pragma once

#include <stdint.h>

namespace quick_reorder {

// An order started this soon after the last production ended skips preheat.
constexpr uint32_t WINDOW_MS = 5UL * 60UL * 1000UL;

// True when the pans are still hot from recent production and Temp Check can catch a
// cooled pan. Unsigned subtraction keeps this millis()-wrap safe.
inline bool shouldSkipPreheat(bool productionEnded, uint32_t productionEndMs,
                              uint32_t orderStartMs, bool tempCheckEnabled) {
    return productionEnded && tempCheckEnabled &&
           orderStartMs - productionEndMs <= WINDOW_MS;
}

}  // namespace quick_reorder
