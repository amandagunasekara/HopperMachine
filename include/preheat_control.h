#pragma once

#include <cstdint>
#include "pan_temp_limits.h"

namespace preheat_control {

constexpr uint32_t NOTCH_DEBOUNCE_MS = 50;
constexpr uint8_t PAN_COUNT = 4;
constexpr float TARGET_OFFSET_C = 5.0f;          // Preheat finishes this far below the pour minimum
constexpr float TARGET_TEMP_C = MIN_PAN_TEMP_C - TARGET_OFFSET_C;
constexpr float REMINDER_TEMP_C = 130.0f;        // Third-burner reminder threshold
constexpr float HOT_TEMP_C = 145.0f;
constexpr float COLD_BAND_C = 80.0f;           // Coldest pan below this: cold hold
constexpr float WARM_BAND_C = 115.0f;          // Coldest pan below this: warm hold
constexpr float PREHEAT_COOL_TEMP_C = 140.0f;  // Preheat forced-air cooling above this
constexpr uint32_t COLD_DWELL_MS = 8000;
constexpr uint32_t WARM_DWELL_MS = 5000;
constexpr uint32_t HOT_DWELL_MS = 3000;

// Hold selection: ADAPTIVE (survey lap, then measured holds) or FIXED (8/5/3 s bands above).
enum class HoldMode : uint8_t { FIXED, ADAPTIVE };
constexpr HoldMode HOLD_MODE = HoldMode::ADAPTIVE;

constexpr uint32_t MEASURE_DWELL_MS = 1000;      // Survey / minimum adaptive hold
constexpr uint32_t MAX_ADAPTIVE_HOLD_MS = 8000;  // Longest adaptive hold at one stop
constexpr float TARGET_MARGIN_C = 2.0f;          // Aim this far above the completion temperature
constexpr float DEFAULT_RATE_CPS = 0.6f;         // Heating rate until a pan has two readings
constexpr float MAX_RATE_CPS = 3.0f;             // Clamp for a learned heating rate
constexpr uint32_t DEFAULT_MOVE_MS = 4870;       // Carousel advance time until one is measured
constexpr uint32_t SETTLE_MS = 500;              // Station 1 reading counts only after this stop time
constexpr uint32_t MAX_MEASURE_HOLD_MS = 3000;   // Longest wait for a settled reading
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
    COLD,  // any pan below COLD_BAND_C, or not yet measured
    WARM,  // every pan at least COLD_BAND_C, any below WARM_BAND_C
    HOT    // every pan at least WARM_BAND_C
};

// Coldest latest reading; returns false when any pan has not been measured yet.
inline bool coldestReading(const float (&panTemps)[PAN_COUNT],
                           const bool (&panTempKnown)[PAN_COUNT],
                           float &coldestC) {
    bool allKnown = true;
    bool haveReading = false;
    for (uint8_t pan = 0; pan < PAN_COUNT; ++pan) {
        if (!panTempKnown[pan]) {
            allKnown = false;
            continue;
        }
        if (!haveReading || panTemps[pan] < coldestC) coldestC = panTemps[pan];
        haveReading = true;
    }
    return allKnown;
}

// Hold for the index about to begin, set by the coldest pan.
inline DwellStage selectDwellStage(const float (&panTemps)[PAN_COUNT],
                                   const bool (&panTempKnown)[PAN_COUNT]) {
    float coldestC = 0.0f;
    if (!coldestReading(panTemps, panTempKnown, coldestC)) return DwellStage::COLD;
    if (coldestC < COLD_BAND_C) return DwellStage::COLD;
    if (coldestC < WARM_BAND_C) return DwellStage::WARM;
    return DwellStage::HOT;
}

inline uint32_t dwellMsFor(DwellStage stage) {
    switch (stage) {
        case DwellStage::COLD: return COLD_DWELL_MS;
        case DwellStage::WARM: return WARM_DWELL_MS;
        case DwellStage::HOT:  return HOT_DWELL_MS;
    }
    return COLD_DWELL_MS;
}

inline const char *dwellStageName(DwellStage stage) {
    switch (stage) {
        case DwellStage::COLD: return "cold";
        case DwellStage::WARM: return "warm";
        case DwellStage::HOT:  return "hot";
    }
    return "cold";
}

inline uint32_t stationDwellMs(const float (&panTemps)[PAN_COUNT],
                               const bool (&panTempKnown)[PAN_COUNT]) {
    return dwellMsFor(selectDwellStage(panTemps, panTempKnown));
}

// Advances until `pan` reaches Station 1 when `stationOnePan` is there now (0 = at Station 1).
inline uint8_t stopsUntilStationOne(uint8_t pan, uint8_t stationOnePan) {
    return static_cast<uint8_t>((pan % PAN_COUNT + PAN_COUNT - stationOnePan % PAN_COUNT) %
                                PAN_COUNT);
}

// Heating rate (C per active second) between two settled readings; default when unusable.
inline float learnedRate(float previousC, uint32_t previousAtMs,
                         float currentC, uint32_t currentAtMs) {
    if (currentAtMs <= previousAtMs || currentAtMs - previousAtMs < 1000) {
        return DEFAULT_RATE_CPS;
    }
    const float rate = (currentC - previousC) * 1000.0f /
                       static_cast<float>(currentAtMs - previousAtMs);
    if (!(rate > 0.0f)) return DEFAULT_RATE_CPS;
    return rate > MAX_RATE_CPS ? MAX_RATE_CPS : rate;
}

// Adaptive hold for the stop about to begin. Holds longer than the measure hold only when
// the extra time lets every cold pan reach target + margin at its next reading this lap.
inline uint32_t adaptiveHoldMs(const float (&panTemps)[PAN_COUNT],
                               const bool (&panTempKnown)[PAN_COUNT],
                               const uint32_t (&readAtMs)[PAN_COUNT],
                               const float (&ratesCps)[PAN_COUNT],
                               uint8_t stationOnePan, uint32_t nowMs, uint32_t moveMs,
                               int *decidingPan = nullptr) {
    if (decidingPan != nullptr) *decidingPan = -1;
    for (uint8_t pan = 0; pan < PAN_COUNT; ++pan) {
        if (!panTempKnown[pan]) return MEASURE_DWELL_MS;  // Survey lap
    }
    constexpr uint32_t maxExtraPerStop = MAX_ADAPTIVE_HOLD_MS - MEASURE_DWELL_MS;
    float maxExtraMs = 0.0f;
    for (uint8_t pan = 0; pan < PAN_COUNT; ++pan) {
        if (panTemps[pan] >= TARGET_TEMP_C) continue;
        const uint8_t stops = stopsUntilStationOne(pan, stationOnePan);
        if (stops == 0) return MEASURE_DWELL_MS;  // Station 1 has no burner
        const float rate = ratesCps[pan] > 0.0f ? ratesCps[pan] : DEFAULT_RATE_CPS;
        const uint32_t sinceRead = nowMs >= readAtMs[pan] ? nowMs - readAtMs[pan] : 0;
        const uint32_t untilNextRead = MEASURE_DWELL_MS + stops * (moveMs + MEASURE_DWELL_MS);
        const float predictedC =
            panTemps[pan] + rate * static_cast<float>(sinceRead + untilNextRead) / 1000.0f;
        const float needC = TARGET_TEMP_C + TARGET_MARGIN_C - predictedC;
        if (needC <= 0.0f) continue;
        const float extraMs = needC / rate * 1000.0f;
        if (extraMs > static_cast<float>(stops * maxExtraPerStop)) return MEASURE_DWELL_MS;
        if (extraMs > maxExtraMs) {
            maxExtraMs = extraMs;
            if (decidingPan != nullptr) *decidingPan = pan;
        }
    }
    const uint32_t extra = maxExtraMs >= static_cast<float>(maxExtraPerStop)
                               ? maxExtraPerStop
                               : static_cast<uint32_t>(maxExtraMs + 0.5f);
    return MEASURE_DWELL_MS + extra;
}

// A hold ends at its selected time once a settled reading exists, or at the measure cap.
inline bool holdComplete(uint32_t elapsedMs, uint32_t dwellMs, bool settledReading) {
    if (elapsedMs < dwellMs) return false;
    return settledReading || elapsedMs >= MAX_MEASURE_HOLD_MS;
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
        if (panTempKnown[pan] && panTemps[pan] > REMINDER_TEMP_C &&
            ++pansAboveReminderTemp >= 3) {
            return true;
        }
    }
    return false;
}

}  // namespace preheat_control
