#ifndef SERVER_ATTACK_H
#define SERVER_ATTACK_H

#include <raylib.h>
#include <stdint.h>
#include "enemy.h"

#include "../../shared/include/player.h"
#include "../../shared/include/spell.h"

struct World;

void spell_init(Player *player,Spell *spell);

/* Lance une flèche : part de la position du joueur (A) en ligne droite vers
   la position de la cible la plus proche au moment du lancer (B). */
void spell_cast(struct World *world, Player *player, Spell *spell);

/* Fait avancer la flèche en ligne droite (dir * velocity * dt) et la fait
   disparaitre (health = 0) si elle touche une entité ou si sa durée de vie expire. */
void spell_update(struct World *world, Spell *spell, float dt);

Enemy target_spell(struct World *world, Spell *spell);

#endif
