#pragma once

#include <cstdint>

namespace maintenance_control {

enum class SpreadSeekResult : uint8_t {
    SEARCHING,
    FOUND,
    FAILED
};

class FreshSpreadSeek {
public:
    explicit FreshSpreadSeek(bool sensorActiveAtStart, long maxTravelSteps)
        : lastSensorActive_(sensorActiveAtStart),
          maxTravelSteps_(maxTravelSteps) {}

    SpreadSeekResult observe(bool sensorActive,
                             long travelSteps,
                             bool interrupted = false) {
        if (result_ != SpreadSeekResult::SEARCHING) return result_;
        if (interrupted) {
            result_ = SpreadSeekResult::FAILED;
            return result_;
        }
        if (!lastSensorActive_ && sensorActive) {
            result_ = SpreadSeekResult::FOUND;
            return result_;
        }
        lastSensorActive_ = sensorActive;
        if (travelSteps >= maxTravelSteps_) result_ = SpreadSeekResult::FAILED;
        return result_;
    }

private:
    bool lastSensorActive_;
    long maxTravelSteps_;
    SpreadSeekResult result_ = SpreadSeekResult::SEARCHING;
};

class SpreadReference {
public:
    void invalidate() { valid_ = false; }
    void establish() { valid_ = true; }
    bool isValid() const { return valid_; }

private:
    bool valid_ = false;
};

class MaintenanceSetupGate {
public:
    void verifyLidOpen() { lidOpen_ = true; }
    void verifySpreadReference() {
        if (lidOpen_) spreadReferenced_ = true;
    }
    bool mayRotateCarousel() const { return lidOpen_ && spreadReferenced_; }

private:
    bool lidOpen_ = false;
    bool spreadReferenced_ = false;
};

}  // namespace maintenance_control
