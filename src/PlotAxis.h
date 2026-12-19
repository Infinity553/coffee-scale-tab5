#pragma once
#include <cmath>

// Seconds between the vertical grid lines of a plot that spans `seconds`.
// Very long spans get wider steps, so the number of labels stays small.
inline float plotTimeStep(float seconds) {
  if (seconds <= 40) return 5;
  if (seconds <= 80) return 10;
  if (seconds <= 160) return 20;
  if (seconds <= 360) return 60;
  if (seconds <= 1440) return 120;
  return ceilf(seconds / 12 / 60) * 60;
}
