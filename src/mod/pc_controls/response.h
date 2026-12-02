// Pure input transformations. No window, runtime or guest-memory dependencies.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pc_controls
{
  inline int16_t RemapDeadzone(int16_t value, int percent, int response_start)
  {
    if (percent >= 30) return value; // retain the original game's response
    const double magnitude = std::abs(int(value));
    const double cutoff = 32767.0 * std::clamp(percent, 0, 30) / 100.0;
    if (magnitude <= cutoff) return 0;
    const double travel = (magnitude - cutoff) / (32767.0 - cutoff);
    const int result = int(std::lround(response_start + travel * (32767 - response_start)));
    return int16_t(value < 0 ? -std::min(result, 32767) : std::min(result, 32767));
  }

  inline int16_t SteeringAxis(double counts, double sensitivity, int response_start)
  {
    if (!std::isfinite(counts) || counts == 0.0) return 0;
    // A small movement clears the game's threshold; larger sweeps approach full
    // deflection smoothly rather than immediately clipping a linear multiplier.
    const double travel = -std::expm1(-std::abs(counts) * sensitivity / 48.0);
    const int result = int(std::lround(response_start + (32767 - response_start) * travel));
    return int16_t(counts < 0.0 ? -result : result);
  }
}
