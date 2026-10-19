#pragma once

#include <cstdint>

namespace pause_control {

inline bool isNewDirectionGesture(int8_t direction, int8_t previousDirection) {
    return direction != 0 && direction != previousDirection;
}

inline int8_t analogDirection(int sample, int center, int deadZone) {
    if (sample < center - deadZone) return -1;
    if (sample > center + deadZone) return 1;
    return 0;
}

inline bool shouldRequestPause(bool pausePending, bool paused) {
    return !pausePending && !paused;
}

inline bool shouldRequestResume(bool pausePending, bool paused, bool resumePending) {
    return pausePending || paused || resumePending;
}

inline uint32_t remainingAfterElapsed(uint32_t remainingMs, uint32_t elapsedMs) {
    return elapsedMs >= remainingMs ? 0 : remainingMs - elapsedMs;
}

}  // namespace pause_control
