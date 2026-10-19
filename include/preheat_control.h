#pragma once

#include <cstdint>

namespace preheat_control {

constexpr uint32_t NOTCH_DEBOUNCE_MS = 50;
constexpr uint8_t PAN_COUNT = 4;
constexpr float TARGET_TEMP_C = 130.0f;
constexpr float HOT_TEMP_C = 145.0f;
constexpr uint32_t FIRST_CYCLE_DWELL_MS = 8000;
constexpr uint32_t STANDARD_DWELL_MS = 5000;
constexpr uint32_t HOT_DWELL_MS = 3000;
constexpr uint32_t BURNER_PRIORITY_DWELL_MS = 5000;
constexpr uint32_t PASS_THROUGH_DWELL_MS = 1500;
constexpr float FAST_DWELL_THRESHOLD_C = 100.0f;
constexpr uint8_t NO_STATION = 0;
constexpr uint8_t STATION_1 = 1;
constexpr uint8_t STATION_2 = 2;
constexpr uint8_t STATION_3 = 3;
constexpr uint8_t STATION_4 = 4;

enum class FreshNotchAction : uint8_t {
    WAITING,
    CLEAR_CONFIRMED,
    STOP_AT_NOTCH,
    REJECTED,
    VALIDATED
};

class FreshNotchValidator {
public:
    FreshNotchAction observe(bool sensorActive, uint32_t nowMs) {
        switch (phase_) {
            case Phase::WAITING_FOR_CLEAR:
                if (sensorActive) {
                    clearTiming_ = false;
                    return FreshNotchAction::WAITING;
                }
                if (!clearTiming_) {
                    clearSinceMs_ = nowMs;
                    clearTiming_ = true;
                    return FreshNotchAction::WAITING;
                }
                if (nowMs - clearSinceMs_ >= NOTCH_DEBOUNCE_MS) {
                    phase_ = Phase::WAITING_FOR_NOTCH;
                    return FreshNotchAction::CLEAR_CONFIRMED;
                }
                return FreshNotchAction::WAITING;

            case Phase::WAITING_FOR_NOTCH:
                if (!sensorActive) return FreshNotchAction::WAITING;
                phase_ = Phase::VERIFYING_NOTCH;
                activeSinceMs_ = nowMs;
                return FreshNotchAction::STOP_AT_NOTCH;

            case Phase::VERIFYING_NOTCH:
                if (!sensorActive) {
                    phase_ = Phase::WAITING_FOR_CLEAR;
                    clearSinceMs_ = nowMs;
                    clearTiming_ = true;
                    return FreshNotchAction::REJECTED;
                }
                if (nowMs - activeSinceMs_ >= NOTCH_DEBOUNCE_MS) {
                    phase_ = Phase::VALIDATED;
                    return FreshNotchAction::VALIDATED;
                }
                return FreshNotchAction::WAITING;

            case Phase::VALIDATED:
                return FreshNotchAction::VALIDATED;
        }
        return FreshNotchAction::WAITING;
    }

private:
    enum class Phase : uint8_t {
        WAITING_FOR_CLEAR,
        WAITING_FOR_NOTCH,
        VERIFYING_NOTCH,
        VALIDATED
    };

    Phase phase_ = Phase::WAITING_FOR_CLEAR;
    bool clearTiming_ = false;
    uint32_t clearSinceMs_ = 0;
    uint32_t activeSinceMs_ = 0;
};

inline bool allPansAtTarget(const float (&panTemps)[PAN_COUNT],
                            const bool (&panTempKnown)[PAN_COUNT]) {
    for (uint8_t pan = 0; pan < PAN_COUNT; ++pan) {
        if (!panTempKnown[pan] || panTemps[pan] < TARGET_TEMP_C) return false;
    }
    return true;
}

inline bool hasColdPan(const float (&panTemps)[PAN_COUNT],
                       const bool (&panTempKnown)[PAN_COUNT]) {
    for (uint8_t pan = 0; pan < PAN_COUNT; ++pan) {
        if (panTempKnown[pan] && panTemps[pan] < TARGET_TEMP_C) return true;
    }
    return false;
}

enum class DwellStage : uint8_t {
    FIRST_CYCLE,
    BURNER_PRIORITY,
    PASS_THROUGH,
    HOT,
    STANDARD
};

// Pan at Station `station` (1-4) when `stationOnePan` is at Station 1.
inline uint8_t panAtStation(uint8_t stationOnePan, uint8_t station) {
    return static_cast<uint8_t>(
        (stationOnePan + PAN_COUNT - (station - STATION_1) % PAN_COUNT) % PAN_COUNT);
}

inline bool isKnownColdPan(uint8_t pan, const float (&panTemps)[PAN_COUNT],
                           const bool (&panTempKnown)[PAN_COUNT]) {
    return panTempKnown[pan] && panTemps[pan] < TARGET_TEMP_C;
}

// Stage for the carousel index about to begin; the first matching rule wins.
inline DwellStage selectDwellStage(uint32_t indexCount,
                                   const float (&panTemps)[PAN_COUNT],
                                   const bool (&panTempKnown)[PAN_COUNT],
                                   uint8_t stationOnePan) {
    if (indexCount < PAN_COUNT) return DwellStage::FIRST_CYCLE;
    stationOnePan %= PAN_COUNT;
    if (isKnownColdPan(panAtStation(stationOnePan, STATION_2), panTemps, panTempKnown) ||
        isKnownColdPan(panAtStation(stationOnePan, STATION_3), panTemps, panTempKnown)) {
        return DwellStage::BURNER_PRIORITY;
    }
    if (panTempKnown[stationOnePan] && panTemps[stationOnePan] >= TARGET_TEMP_C) {
        return DwellStage::PASS_THROUGH;
    }
    for (uint8_t pan = 0; pan < PAN_COUNT; ++pan) {
        if (!panTempKnown[pan] || !(panTemps[pan] > FAST_DWELL_THRESHOLD_C)) {
            return DwellStage::STANDARD;
        }
    }
    return DwellStage::HOT;
}

inline uint32_t dwellMsFor(DwellStage stage) {
    switch (stage) {
        case DwellStage::FIRST_CYCLE:     return FIRST_CYCLE_DWELL_MS;
        case DwellStage::BURNER_PRIORITY: return BURNER_PRIORITY_DWELL_MS;
        case DwellStage::PASS_THROUGH:    return PASS_THROUGH_DWELL_MS;
        case DwellStage::HOT:             return HOT_DWELL_MS;
        case DwellStage::STANDARD:        return STANDARD_DWELL_MS;
    }
    return STANDARD_DWELL_MS;
}

inline const char *dwellStageName(DwellStage stage) {
    switch (stage) {
        case DwellStage::FIRST_CYCLE:     return "first-cycle";
        case DwellStage::BURNER_PRIORITY: return "burner-priority";
        case DwellStage::PASS_THROUGH:    return "pass-through";
        case DwellStage::HOT:             return "hot";
        case DwellStage::STANDARD:        return "standard";
    }
    return "standard";
}

inline uint32_t stationDwellMs(uint32_t indexCount,
                               const float (&panTemps)[PAN_COUNT],
                               const bool (&panTempKnown)[PAN_COUNT],
                               uint8_t stationOnePan) {
    return dwellMsFor(selectDwellStage(indexCount, panTemps, panTempKnown, stationOnePan));
}

inline uint8_t nextRouteStation(uint8_t station) {
    if (station < STATION_1 || station > STATION_4) return NO_STATION;
    return station == STATION_4 ? STATION_1 : station + 1;
}

// Pan identity at Station 1 after the carousel advances `notches` stations.
inline uint8_t panAfterNotches(uint8_t pan, uint32_t notches) {
    return static_cast<uint8_t>((pan + notches % PAN_COUNT) % PAN_COUNT);
}

// Burner-route station after `steps` carousel advances; unrouted stays unrouted.
inline uint8_t advanceRoute(uint8_t station, uint32_t steps) {
    for (uint32_t step = 0; step < steps % PAN_COUNT; ++step) {
        station = nextRouteStation(station);
    }
    return station;
}

inline bool shouldRemindTurnOffThirdBurner(const float (&panTemps)[PAN_COUNT],
                                           const bool (&panTempKnown)[PAN_COUNT]) {
    uint8_t pansAboveReminderTemp = 0;
    for (uint8_t pan = 0; pan < PAN_COUNT; ++pan) {
        if (panTempKnown[pan] && panTemps[pan] > TARGET_TEMP_C &&
            ++pansAboveReminderTemp >= 3) {
            return true;
        }
    }
    return false;
}

}  // namespace preheat_control
