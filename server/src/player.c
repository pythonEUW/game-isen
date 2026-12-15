#include "player.h"
#include "game_config.h"
#include <raylib.h>
#include <raymath.h>

#define BASE_XP 100

void player_inventory_init(InventoryPacket *inventory, uint32_t id)
{
    *inventory = (InventoryPacket){
        .type = PACKET_INVENTORY,
        .player_id = id,
        .count = 0,
    };
}

void player_init(Player *player, InventoryPacket *inventory, uint32_t id)
{
    *player = (Player){
        .id = id,
        .pos = {0.0f, 0.0f},
        .health = 100,
        .speed = 1,
        .active = true,
        .level = 1,
        .xp = 0,
    };

    player_inventory_init(inventory, id);
}

void player_update(Player *player)
{

    Vector2 move;

    if(player->active){
        move = (Vector2){player->input_x*player->speed, player->input_y*player->speed};
    } else {
        move = (Vector2){0.0f, 0.0f};
    }

    player->pos = Vector2Add(player->pos, move);
}

long long xp_needed_for_level(int level) {
    double d = (double)(level - 1);
    return (long long)(BASE_XP * d * d);
}

long long xp_to_next_level(Player *player) {
    return xp_needed_for_level(player->level + 1) - xp_needed_for_level(player->level);
}

void spell_selection(uint32_t *out, size_t max, size_t *count) {
    size_t n = 0;
    if (max > n) out[n++] = SPELL_ATTACK_SPEED;  /* 1 = Rafale (attack speed) */
    if (max > n) out[n++] = SPELL_MOVE_SPEED;    /* 2 = Bottes legeres (vitesse) */
    if (max > n) out[n++] = SPELL_MULTI_ARROW;   /* 3 = Tir multiple (1/2/cone) */
    if (max > n) out[n++] = SPELL_DAMAGE_UP;     /* 4 = Puissance (degats) */
    *count = n;
}
