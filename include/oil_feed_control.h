#pragma once

#include <stddef.h>
#include <stdio.h>

namespace oil_feed_control {

static const int MIN_DURATION_MS = 100;
static const int MAX_DURATION_MS = 10000;
static const int DURATION_STEP_MS = 100;

inline int clampDurationMs(int durationMs) {
    if (durationMs < MIN_DURATION_MS) return MIN_DURATION_MS;
    if (durationMs > MAX_DURATION_MS) return MAX_DURATION_MS;
    return durationMs;
}

inline int increaseDurationMs(int durationMs) {
    const int bounded = clampDurationMs(durationMs);
    return bounded > MAX_DURATION_MS - DURATION_STEP_MS
        ? MAX_DURATION_MS
        : bounded + DURATION_STEP_MS;
}

inline int decreaseDurationMs(int durationMs) {
    const int bounded = clampDurationMs(durationMs);
    return bounded < MIN_DURATION_MS + DURATION_STEP_MS
        ? MIN_DURATION_MS
        : bounded - DURATION_STEP_MS;
}

inline bool formatDuration(char* output, size_t outputSize, int durationMs) {
    if (output == nullptr || outputSize == 0) return false;
    const int bounded = clampDurationMs(durationMs);
    const int written = snprintf(output, outputSize, "%d.%ds",
                                 bounded / 1000, (bounded / 100) % 10);
    return written >= 0 && static_cast<size_t>(written) < outputSize;
}

}  // namespace oil_feed_control
