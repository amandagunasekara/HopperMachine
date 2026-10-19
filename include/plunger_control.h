#pragma once

#include <stdint.h>

namespace plunger_control {

// Tagged EEPROM encoding for the CCW PWM drop: upper 24 bits hold the tag,
// low 8 bits hold the value, so legacy flash bytes never pass as a setting.
static const uint32_t CCW_DROP_TAG = 0x43505700UL;  // "CPW"
static const uint32_t CCW_DROP_TAG_MASK = 0xFFFFFF00UL;
static const int DEFAULT_CCW_PWM_DROP = 150;
static const int MAX_PWM = 255;

inline int clampPwm(int value) {
    if (value < 0) return 0;
    if (value > MAX_PWM) return MAX_PWM;
    return value;
}

inline uint32_t encodeDrop(int value) {
    return CCW_DROP_TAG | static_cast<uint32_t>(clampPwm(value));
}

inline bool isValidSetting(uint32_t raw) {
    return (raw & CCW_DROP_TAG_MASK) == CCW_DROP_TAG;
}

inline uint32_t defaultSetting() {
    return encodeDrop(DEFAULT_CCW_PWM_DROP);
}

inline uint32_t normalizeSetting(uint32_t raw) {
    return isValidSetting(raw) ? raw : defaultSetting();
}

inline int dropValue(uint32_t raw) {
    return static_cast<int>(normalizeSetting(raw) & 0xFFUL);
}

inline uint32_t increaseDrop(uint32_t raw) {
    return encodeDrop(dropValue(raw) + 1);
}

inline uint32_t decreaseDrop(uint32_t raw) {
    return encodeDrop(dropValue(raw) - 1);
}

// Plunger PWM for the CCW return pass; a drop at or above the CW PWM keeps it off.
inline int ccwPwm(int cwPwm, int drop) {
    const int cw = clampPwm(cwPwm);
    const int d = clampPwm(drop);
    return cw > d ? cw - d : 0;
}

}  // namespace plunger_control
