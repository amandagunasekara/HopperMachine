#pragma once

#include <stdint.h>

namespace cooldown_budget {

// Time kept back for the relay sequence plus the CW and CCW pour passes.
constexpr uint32_t POUR_RESERVE_MS = 15000;

// Cooldown time left in a cycle window after the time already used and the
// pour reserve. Never underflows: returns 0 when nothing is left.
inline uint32_t budgetMs(uint32_t windowMs, uint32_t elapsedMs) {
    if (elapsedMs >= windowMs) return 0;
    const uint32_t left = windowMs - elapsedMs;
    return left > POUR_RESERVE_MS ? left - POUR_RESERVE_MS : 0;
}

// True once active cooldown time has used up the budget.
inline bool expired(uint32_t cooldownActiveMs, uint32_t budgetMs) {
    return cooldownActiveMs >= budgetMs;
}

}  // namespace cooldown_budget
