#ifndef WORLD_H
#define WORLD_H

#include "enemy.h"
#include "game_config.h"
#include "player.h"
#include "map.h"
#include "protocol.h"

/* Boule d'xp lâchée à la mort d'un ennemi, ramassable par un joueur.
   Même convention que les entités : id == 0 = case vide. */
typedef struct {
    uint32_t id;
    Vector2 pos;
    uint32_t xp; /* xp gagnée au ramassage */
} XpOrb;

typedef struct World {
    GameMap map;
    Player players[MAX_PLAYERS];
    InventoryPacket inventories[MAX_PLAYERS]; /* envoyé au client via PACKET_INVENTORY */
    Enemy enemies[MAX_ENEMIES];
    XpOrb xp_orbs[MAX_XP_ORBS];         /* boules d'xp présentes sur la map */
    Spell spells[MAX_PLAYERS][MAX_ARROWS_PER_PLAYER]; /* fleches actives par joueur */
    float attack_cooldown[MAX_PLAYERS]; /* temps restant avant la prochaine attaque du joueur */
    float enemy_attack_cooldown[MAX_ENEMIES]; /* cooldown d'attaque de chaque ennemi */
    float survival_time;
    float enemy_spawn_timer;
    int wave_number;          /* numero de la vague en cours (0 = aucune) */
    float wave_timer;         /* temps restant avant la prochaine vague */
    uint32_t next_entity_id; /* ids uniques pour toutes les entites (players, enemies, orbs) */
} World;

void world_init(World *world);
Player *world_add_player(World *world);
Player *world_find_player(World *world, uint32_t id);
// Inventaire du joueur d'id donné (NULL si absent) : c'est le slot i de
// players[] qui indexe aussi inventories[].
InventoryPacket *world_player_inventory(World *world, uint32_t id);
// Retire du monde l'entité d'id donné (players ou enemies) : remet son slot
// à 0, la case redevient disponible (id == 0) pour une future entité.
// Le flag active ne sert que pour le stun, pas pour la mort.
void world_remove(World *world, uint32_t id);
Enemy *world_add_enemy(World *world, EnemyType type);
Enemy *world_find_enemy(World *world, uint32_t id);
Enemy *world_find_closest_enemy(World *world, Vector2 position);

// Centralisation des pv : un élément à 0 pv est considéré comme mort.
// (health est en uint32_t : il ne peut pas passer sous 0 sans wrap-around,
//  donc "pv < 0" équivaut ici à "pv == 0".)
bool world_is_dead(uint32_t health);

// Seul point d'application des dégâts : saturés à 0 pour éviter le wrap-around.
void world_apply_damage(uint32_t *health, uint32_t damage);

// Despawn centralisé : toute entité présente (id != 0) à 0 pv est retirée
// de la map (slot remis à 0, case disponible). Un ennemi mort lâche une boule
// d'xp de valeur aléatoire (0..2, 0 = pas de boule).
void world_despawn_dead(World *world);

// Fait apparaître une boule d'xp à la position donnée (case libre, id == 0).
void world_spawn_xp_orb(World *world, Vector2 pos, uint32_t xp);

void world_update(World *world, float dt);

#endif
