#pragma once
#include <cstdint>

// Milliseconds from `since` to `now`, or 0 when `since` is the later one.
//
// Weight readings are timestamped in the BLE task while the UI task reads the clock
// itself, so a timestamp can be slightly newer than the "now" it is compared with.
// A plain unsigned subtraction then wraps around to ~4294967 seconds.
// Valid for intervals up to 24 days, also across a millis() overflow.
inline uint32_t elapsedMs(uint32_t now, uint32_t since) {
  int32_t d = (int32_t)(now - since);
  return d > 0 ? (uint32_t)d : 0;
}
