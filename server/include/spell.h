#ifndef SERVER_ATTACK_H
#define SERVER_ATTACK_H

#include <raylib.h>
#include <stdint.h>
#include "enemy.h"

#include "../../shared/include/player.h"
#include "../../shared/include/spell.h"

struct World;

void spell_init(Player *player,Spell *spell);

void spell_update(struct World *world, Spell *spell);

Enemy target_spell(struct World *world, Spell *spell);

#endif
