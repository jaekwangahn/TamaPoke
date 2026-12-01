#pragma once
#include "sport.h"

enum class GymMove : uint8_t { Quick, Heavy, Pulse, Guard };

struct GymFighter {
  int16_t dex;
  int hp, maxHp, attack, defense, speed;
};

inline GymFighter gymFighter(const Athlete &a, int level) {
  const auto &d = companionEntry(a.dex);
  const int rank = level * 80 / (level + 80);
  const int hp = 36 + d.bHp / 2 + rank;
  return {a.dex, hp, hp, 12 + d.bAtk * a.geneAtk / 200 + a.trAtk / 3 + rank,
          12 + d.bDef * a.geneDef / 200 + a.trDef / 3 + rank,
          d.bSpe * a.geneSpe / 100 + a.trSpe / 2 + rank};
}

inline int gymStrikeDamage(const GymFighter &attacker, const GymFighter &target,
                           GymMove move, bool guarding) {
  if (move == GymMove::Guard) return 0;
  const int power = move == GymMove::Heavy ? 31 : move == GymMove::Pulse ? 25 : 19;
  int damage = 3 + power * attacker.attack / (target.defense + 20);
  if (guarding) damage = (damage + 2) / 3;
  return damage < target.hp ? damage : target.hp;
}

struct GymTurn {
  int dealt = 0, taken = 0;
};

inline int gymMoveSpeed(const GymFighter &fighter, GymMove move) {
  return fighter.speed + (move == GymMove::Quick ? 35 : move == GymMove::Pulse ? 12 : 0);
}

inline GymTurn gymResolveTurn(GymFighter &mine, GymFighter &rival, GymMove attack, GymMove reply) {
  GymTurn result;
  if (!mine.hp || !rival.hp) return result;
  const int mySpeed = gymMoveSpeed(mine, attack);
  const int rivalSpeed = gymMoveSpeed(rival, reply);
  if (mySpeed >= rivalSpeed) {
    result.dealt = gymStrikeDamage(mine, rival, attack, reply == GymMove::Guard);
    rival.hp -= result.dealt;
    if (rival.hp) result.taken = gymStrikeDamage(rival, mine, reply, attack == GymMove::Guard);
    mine.hp -= result.taken;
  } else {
    result.taken = gymStrikeDamage(rival, mine, reply, attack == GymMove::Guard);
    mine.hp -= result.taken;
    if (mine.hp) result.dealt = gymStrikeDamage(mine, rival, attack, reply == GymMove::Guard);
    rival.hp -= result.dealt;
  }
  return result;
}
