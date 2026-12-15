#ifndef SERVER_ATTACK_H
#define SERVER_ATTACK_H

#include <raylib.h>
#include <stdint.h>
#include "enemy.h"

#include "../../shared/include/player.h"
#include "../../shared/include/spell.h"
#include "../../shared/include/protocol.h"

struct World;

void spell_init(Player *player,Spell *spell);

/* Lance une ou plusieurs fleches selon le niveau du sort Tir multiple :
   niveau 1 = 1 fleche, 2 = 2 fleches paralleles, 3+ = cone de 3 fleches.
   Remplit spells_out[0..MAX_ARROWS_PER_PLAYER-1], retourne le nombre de fleches tirees. */
int spell_cast(struct World *world, Player *player, Spell *spells_out, const InventoryPacket *inv);

/* Fait avancer la fleche en ligne droite (dir * velocity * dt) et la fait
   disparaitre (health = 0) si elle touche une entite ou si sa duree de vie expire. */
void spell_update(struct World *world, Spell *spell, float dt);

Enemy target_spell(struct World *world, Spell *spell);

/* --- Helpers : niveau d'un sort dans l'inventaire (0 = non possede) --- */
uint32_t inventory_spell_level(const InventoryPacket *inv, uint32_t spell_id);

/* Calcule le cooldown d'attaque effectif (avec Rafale). */
float player_attack_cooldown(const InventoryPacket *inv);
/* Calcule les degats d'une fleche (avec Puissance). */
uint32_t player_arrow_damage(const InventoryPacket *inv);
/* Calcule la vitesse de deplacement effective (avec Bottes legeres). */
float player_move_speed(const InventoryPacket *inv);
/* Nombre de fleches tirees (avec Tir multiple). */
int player_arrow_count(const InventoryPacket *inv);

#endif
