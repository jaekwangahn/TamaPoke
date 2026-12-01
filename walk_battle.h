#pragma once
#include <stdint.h>

constexpr uint32_t WALK_BATTLE_STEPS = 500;
constexpr uint8_t WALK_EGG_CAPACITY = 12;

struct WalkEgg {
  int16_t dex = 0;
  uint8_t grade = 0;
};

struct WalkBattleProgress {
  uint32_t checkpoint = 0;
  uint32_t medals = 0;
  WalkEgg eggs[WALK_EGG_CAPACITY]{};
  uint8_t count = 0;

  bool ready(uint32_t steps) const {
    return count < WALK_EGG_CAPACITY && steps >= checkpoint &&
           steps - checkpoint >= WALK_BATTLE_STEPS;
  }

  bool begin(uint32_t steps) {
    if (!ready(steps)) return false;
    checkpoint += WALK_BATTLE_STEPS;
    return true;
  }

  bool win(WalkEgg egg) {
    if (count >= WALK_EGG_CAPACITY) return false;
    eggs[count++] = egg;
    ++medals;
    return true;
  }
};

inline uint8_t walkEggGrade(int roll) {
  return roll < 65 ? 0 : roll < 93 ? 1 : 2;
}

inline int walkRivalLevel(int level, int offset) {
  const int result = level + offset;
  return result < 1 ? 1 : result > 999 ? 999 : result;
}
