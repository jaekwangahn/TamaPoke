#pragma once
#include <stdint.h>

// A shuffled deck indexed by local calendar day. Stable across restarts
// and pet changes, with each picture shown once before the deck repeats.
constexpr int DAILY_BG_BASE = 32;
inline int dailyBackground(uint32_t localEpoch) {
  constexpr uint8_t deck[] = {
    12, 4, 19, 7, 2, 14, 25, 8, 13, 6, 18, 22, 1,
    24, 10, 5, 17, 3, 21, 16, 11, 26, 20, 9, 23, 15
  };
  return DAILY_BG_BASE + deck[(localEpoch / 86400UL) % sizeof(deck)] - 1;
}
