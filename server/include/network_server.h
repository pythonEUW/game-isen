
#ifndef NETWORK_SERVER_H
#define NETWORK_SERVER_H

#include <enet/enet.h>
#include "world.h"

typedef struct {
    ENetHost *host;
    uint32_t broadcast_enemy_ids[MAX_ENEMIES];
} NetworkServer;

int network_server_init(NetworkServer *network);
int network_server_poll(NetworkServer *network, World *world);
void network_server_close(NetworkServer *network);
void network_broadcast_player_state(
    NetworkServer *network,
    Player *player
);

void network_broadcast_enemy_state(
    NetworkServer *network,
    Enemy *enemy
);

void network_broadcast_spell_state(
    NetworkServer *network,
    const Spell *spell,
    uint8_t active
);

void network_broadcast_xp_orb_state(
    NetworkServer *network,
    const XpOrb *orb
);

void network_broadcast_world_state(
    NetworkServer *network,
    World *world
);
void network_send_level_up(
    NetworkServer *network,
    Player *player
);

/* Envoie l'inventaire du joueur (PACKET_INVENTORY) au peer concerné. */
void network_send_inventory(
    NetworkServer *network,
    const InventoryPacket *inventory
);

#endif
