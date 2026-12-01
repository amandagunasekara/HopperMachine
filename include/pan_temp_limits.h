#pragma once

// Production pan temperature window; preheat finishes at the same minimum.
constexpr float MIN_PAN_TEMP_C = 135.0f;  // Below: too cold, retry then skip pour
constexpr float MAX_PAN_TEMP_C = 145.0f;  // Above: forced-air cooldown
