#pragma once

#include <stdint.h>

namespace preheat_bypass_control {

static const uint64_t DISABLED_TAG = 0x5052454845415400ULL;
static const uint64_t ENABLED_TAG = 0x5052454845415401ULL;

inline bool isValidTag(uint64_t tag) {
    return tag == DISABLED_TAG || tag == ENABLED_TAG;
}

inline bool isEnabled(uint64_t tag) {
    return tag == ENABLED_TAG;
}

inline uint64_t tagFor(bool enabled) {
    return enabled ? ENABLED_TAG : DISABLED_TAG;
}

inline uint64_t defaultTag() {
    return DISABLED_TAG;
}

inline uint64_t normalizeTag(uint64_t tag) {
    return isValidTag(tag) ? tag : defaultTag();
}

}  // namespace preheat_bypass_control
