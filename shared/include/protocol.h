#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "player.h"
#include "enemy.h"

#include <stdint.h>

#define GAME_PORT 7777
#define MAX_PLAYERS 4
#define ENET_CHANNEL_COUNT 2
#define MAX_SPELLS 5

typedef enum {
    PACKET_PLAYER_STATE = 1,
    PACKET_PLAYER_INPUT = 2,
    PACKET_WELCOME = 3,
    PACKET_INVENTORY = 4,
    PACKET_LEVEL_UP = 5,
    PACKET_SPELL_CHOICE = 6,
    PACKET_ENEMY_STATE = 7,
    PACKET_SPELL_STATE = 8,
    PACKET_XP_ORB = 9
} PacketType;

typedef struct {
    uint8_t type;
    uint32_t id;
    float x;
    float y;
    int32_t health;
    int32_t level;
    int32_t xp;
    uint8_t active;
} PlayerStatePacket;

typedef struct {
    uint8_t type;
    int8_t input_x;
    int8_t input_y;
} PlayerInputPacket;

typedef struct {
    uint8_t type;
    uint32_t id;
} WelcomePacket;

typedef struct {
    uint8_t type;
    uint32_t player_id;
    uint32_t new_level;
} LevelUpPacket;

typedef struct {
    uint32_t spell_id;
    uint32_t level;
} InventorySlotPacket;

typedef struct {
    uint8_t type;
    uint32_t player_id;
    uint32_t count;
    InventorySlotPacket slots[MAX_SPELLS];
} InventoryPacket;

typedef struct {
    uint8_t type;
    uint32_t player_id;
    uint32_t spells[3];
} SpellChoicePacket;

typedef struct {
    uint8_t type;
    uint32_t id;
    float x;
    float y;
    int32_t health;
    uint8_t enemy_type;
    uint32_t level;
    uint8_t active;
} EnemyStatePacket;

typedef struct {
    uint8_t type;
    uint32_t id; /* id du joueur lanceur */
    uint8_t arrow_index; /* index de la fleche dans le tir multiple (0..MAX_ARROWS_PER_PLAYER-1) */
    float x;
    float y;
    int32_t health;
    uint32_t level;
    uint8_t active;
} SpellStatePacket;

typedef struct {
    uint8_t type;
    uint32_t id; /* 0 = case vide côté serveur */
    float x;
    float y;
    uint32_t xp; /* xp rapportee au ramassage */
    uint8_t active;
} XpOrbStatePacket;

/* Ajoute un sort à l'inventaire : level + 1 s'il est déjà présent, sinon
   nouveau slot en fin de tableau (level 0 = obtenu à l'instant).
   Retourne l'index du slot, -1 si l'inventaire est plein. */
int inventory_packet_add(InventoryPacket *inv, uint32_t spell_id);

#endif
