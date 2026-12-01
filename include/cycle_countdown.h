#pragma once

#include <stdint.h>

namespace cycle_countdown {

// Active (unpaused) time since startMs: completed pauses plus any ongoing one are excluded.
// Unsigned math is millis()-wrap safe.
inline uint32_t activeElapsedMs(uint32_t nowMs, uint32_t startMs, uint32_t pausedMs,
                                bool paused, uint32_t pauseStartMs) {
    const uint32_t wallElapsed = nowMs - startMs;
    const uint32_t inactive = pausedMs + (paused ? nowMs - pauseStartMs : 0);
    return wallElapsed > inactive ? wallElapsed - inactive : 0;
}

// Remaining active time in a cycle window. Paused time does not count down.
// windowMs == 0 means no active window.
inline uint32_t remainingMs(uint32_t nowMs, uint32_t windowStartMs, uint32_t windowMs,
                            uint32_t pausedMs, bool paused, uint32_t pauseStartMs) {
    if (windowMs == 0) return 0;
    const uint32_t active = activeElapsedMs(nowMs, windowStartMs, pausedMs, paused, pauseStartMs);
    return active < windowMs ? windowMs - active : 0;
}

// Whole seconds shown on the OLED, rounded up so 0s appears only at window end.
inline uint32_t displaySeconds(uint32_t remainingMs) {
    return remainingMs / 1000 + (remainingMs % 1000 != 0 ? 1 : 0);
}

}  // namespace cycle_countdown
