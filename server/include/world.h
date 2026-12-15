#ifndef WORLD_H
#define WORLD_H

#include "inventory.h"
#include "enemy.h"
#include "game_config.h"
#include "player.h"
#include "map.h"
#include "protocol.h"

typedef struct World {
    GameMap map;
    Player players[MAX_PLAYERS];
    Inventory inventories[MAX_PLAYERS];
    Enemy enemies[MAX_ENEMIES];
    Spell spells[MAX_PLAYERS];          /* un spell actif par joueur */
    float attack_cooldown[MAX_PLAYERS]; /* temps restant avant la prochaine attaque */
    float survival_time;
    float enemy_spawn_timer;
    uint32_t next_player_id;
    uint32_t next_enemy_id;
} World;

void world_init(World *world);
Player *world_add_player(World *world);
Player *world_find_player(World *world, uint32_t id);
void world_remove_player(World *world, uint32_t id);
Enemy *world_add_enemy(World *world, EnemyType type);
Enemy *world_find_enemy(World *world, uint32_t id);
void world_remove_enemy(World *world, uint32_t id);
Enemy *world_find_closest_enemy(World *world, Vector2 position);

// Centralisation des pv : un élément à 0 pv est considéré comme mort.
// (health est en uint32_t : il ne peut pas passer sous 0 sans wrap-around,
//  donc "pv < 0" équivaut ici à "pv == 0".)
bool world_is_dead(uint32_t health);

// Seul point d'application des dégâts : saturés à 0 pour éviter le wrap-around.
void world_apply_damage(uint32_t *health, uint32_t damage);

// Despawn centralisé : retire de la map toute entité active dont les pv sont à 0.
void world_despawn_dead(World *world);

void world_update(World *world, float dt);

#endif
