#include "network_client.h"

#include <stdio.h>
#include <math.h>
#include <string.h>

#include "protocol.h"

/* Oublie les offres de level up et l'inventaire (connexion / deconnexion). */
static void reset_levelup(NetworkClient *nc)
{
    nc->last_level = 0;
    nc->offer_count = 0;
    nc->has_inventory = false;
    memset(&nc->inventory, 0, sizeof(nc->inventory));
}

int network_client_connect(NetworkClient *nc, const char *address, uint16_t port)
{
    nc->player_id = 0;
    memset(nc->players, 0, sizeof(nc->players));
    memset(nc->enemies, 0, sizeof(nc->enemies));
    reset_levelup(nc);
    memset(nc->spells, 0, sizeof(nc->spells));
    memset(nc->xp_orbs, 0, sizeof(nc->xp_orbs));
    nc->host = enet_host_create(NULL, 1, ENET_CHANNEL_COUNT, 0, 0);
    if (nc->host == NULL)
    {
        fprintf(stderr, "ENet: impossible de creer le host client.\n");
        nc->peer = NULL;
        return -1;
    }

    ENetAddress addr;
    enet_address_set_host(&addr, address);
    addr.port = port;

    nc->peer = enet_host_connect(nc->host, &addr, ENET_CHANNEL_COUNT, 0);
    if (nc->peer == NULL)
    {
        fprintf(stderr, "ENet: enet_host_connect a echoue.\n");
        return -1;
    }

    ENetEvent event;
    if (enet_host_service(nc->host, &event, 3000) > 0 &&
        event.type == ENET_EVENT_TYPE_CONNECT)
    {
        printf("ENet: connecte au serveur %s:%d\n", address, port);
        return 0;
    }

    printf("ENet: serveur non atteignable sur %s:%d\n", address, port);
    enet_peer_reset(nc->peer);
    nc->peer = NULL;
    return -1;
}

int network_client_send(NetworkClient *nc, const char *msg)
{
    if (nc->peer == NULL)
        return -1;

    ENetPacket *packet = enet_packet_create(msg, strlen(msg) + 1, ENET_PACKET_FLAG_RELIABLE);
    enet_peer_send(nc->peer, 0, packet);
    enet_host_flush(nc->host);
    return 0;
}

int network_client_poll(NetworkClient *nc)
{
    if (nc->host == NULL)
        return -1;

    ENetEvent event;
    int received = 0;
    while (enet_host_service(nc->host, &event, 0) > 0)
    {
        switch (event.type)
        {
        case ENET_EVENT_TYPE_RECEIVE:
            if (event.packet->dataLength == sizeof(WelcomePacket) &&
                event.packet->data[0] == PACKET_WELCOME) {
                WelcomePacket welcome;
                memcpy(&welcome, event.packet->data, sizeof(welcome));
                nc->player_id = welcome.id;
            } else if (event.packet->dataLength == sizeof(LevelUpPacket) &&
                       event.packet->data[0] == PACKET_LEVEL_UP) {
                LevelUpPacket level_up;
                memcpy(&level_up, event.packet->data, sizeof(level_up));
                if (level_up.player_id == nc->player_id) {
                    printf("Niveau %u atteint !\n", level_up.new_level);
                    nc->last_level = level_up.new_level;
                }
            } else if (event.packet->dataLength == sizeof(SpellChoicePacket) &&
                       event.packet->data[0] == PACKET_SPELL_CHOICE) {
                /* Envoye juste apres PACKET_LEVEL_UP : les cartes a afficher. */
                SpellChoicePacket choice;
                memcpy(&choice, event.packet->data, sizeof(choice));
                if (choice.player_id == nc->player_id &&
                    nc->offer_count < LEVELUP_QUEUE_SIZE) {
                    LevelUpOffer *offer = &nc->offers[nc->offer_count++];
                    offer->level = nc->last_level;
                    memcpy(offer->spells, choice.spells, sizeof(offer->spells));
                }
            } else if (event.packet->dataLength == sizeof(InventoryPacket) &&
                       event.packet->data[0] == PACKET_INVENTORY) {
                InventoryPacket inventory;
                memcpy(&inventory, event.packet->data, sizeof(inventory));
                if (inventory.player_id == nc->player_id && inventory.count <= MAX_SPELLS) {
                    nc->inventory = inventory;
                    nc->has_inventory = true;
                }
            } else if (event.packet->dataLength == sizeof(PlayerStatePacket) &&
                       event.packet->data[0] == PACKET_PLAYER_STATE) {
                PlayerStatePacket state;
                memcpy(&state, event.packet->data, sizeof(state));
                if (state.id != 0 && isfinite(state.x) && isfinite(state.y)) {
                    int slot = -1;
                    for (int i = 0; i < MAX_PLAYERS; i++)
                        if (nc->players[i].id == state.id) { slot = i; break; }
                    if (slot < 0 && state.active)
                        for (int i = 0; i < MAX_PLAYERS; i++)
                            if (!nc->players[i].active) { slot = i; break; }
                    if (slot >= 0) nc->players[slot] = state;
                }
            } else if (event.packet->dataLength == sizeof(EnemyStatePacket) &&
                       event.packet->data[0] == PACKET_ENEMY_STATE) {
                EnemyStatePacket state;
                memcpy(&state, event.packet->data, sizeof(state));
                if (state.id != 0 && isfinite(state.x) && isfinite(state.y)) {
                    int slot = -1;
                    for (int i = 0; i < MAX_ENEMIES; i++)
                        if (nc->enemies[i].id == state.id) { slot = i; break; }
                    if (slot < 0 && state.active)
                        for (int i = 0; i < MAX_ENEMIES; i++)
                            if (!nc->enemies[i].active) { slot = i; break; }
                    if (slot >= 0) nc->enemies[slot] = state;
                }
            } else if (event.packet->dataLength == sizeof(SpellStatePacket) &&
                       event.packet->data[0] == PACKET_SPELL_STATE) {
                SpellStatePacket state;
                memcpy(&state, event.packet->data, sizeof(state));
                if (state.id != 0 && isfinite(state.x) && isfinite(state.y)) {
                    /* Cle = (id joueur, arrow_index) : index = joueur * MAX_ARROWS_PER_PLAYER + arrow_index */
                    int slot = -1;
                    for (int i = 0; i < MAX_PLAYERS * MAX_ARROWS_PER_PLAYER; i++)
                        if (nc->spells[i].id == state.id &&
                            nc->spells[i].arrow_index == state.arrow_index) { slot = i; break; }
                    if (slot < 0 && state.active)
                        for (int i = 0; i < MAX_PLAYERS * MAX_ARROWS_PER_PLAYER; i++)
                            if (!nc->spells[i].active) { slot = i; break; }
                    if (slot >= 0) nc->spells[slot] = state;
                }
            } else if (event.packet->dataLength == sizeof(XpOrbStatePacket) &&
                       event.packet->data[0] == PACKET_XP_ORB) {
                XpOrbStatePacket orb;
                memcpy(&orb, event.packet->data, sizeof(orb));
                if (isfinite(orb.x) && isfinite(orb.y)) {
                    int slot = -1;
                    for (int i = 0; i < MAX_XP_ORBS; i++)
                        if (nc->xp_orbs[i].id == orb.id) { slot = i; break; }
                    if (slot < 0 && orb.active)
                        for (int i = 0; i < MAX_XP_ORBS; i++)
                            if (!nc->xp_orbs[i].active) { slot = i; break; }
                    if (slot >= 0) nc->xp_orbs[slot] = orb;
                }
            }
            enet_packet_destroy(event.packet);
            received = 1;
            break;
        case ENET_EVENT_TYPE_DISCONNECT:
            printf("Deconnecte par le serveur.\n");
            nc->peer = NULL;
            nc->player_id = 0;
            memset(nc->players, 0, sizeof(nc->players));
            memset(nc->enemies, 0, sizeof(nc->enemies));
            reset_levelup(nc);
            memset(nc->spells, 0, sizeof(nc->spells));
            memset(nc->xp_orbs, 0, sizeof(nc->xp_orbs));
            return -1;
        default:
            break;
        }
    }
    return received;
}

void network_client_disconnect(NetworkClient *nc)
{
    if (nc->peer != NULL)
    {
        enet_peer_disconnect(nc->peer, 0);

        ENetEvent event;
        while (enet_host_service(nc->host, &event, 1000) > 0 &&
               event.type != ENET_EVENT_TYPE_DISCONNECT)
        {
            if (event.type == ENET_EVENT_TYPE_RECEIVE)
                enet_packet_destroy(event.packet);
        }
        nc->peer = NULL;
    }

    if (nc->host != NULL)
    {
        enet_host_destroy(nc->host);
        nc->host = NULL;
    }
}

int network_client_send_input(NetworkClient *nc, int8_t x, int8_t y)
{
    if (nc->peer == NULL) return -1;
    PlayerInputPacket input = {.type = PACKET_PLAYER_INPUT, .input_x = x, .input_y = y};
    ENetPacket *packet = enet_packet_create(&input, sizeof(input), ENET_PACKET_FLAG_RELIABLE);
    if (packet == NULL) return -1;
    if (enet_peer_send(nc->peer, 0, packet) < 0) {
        enet_packet_destroy(packet);
        return -1;
    }
    enet_host_flush(nc->host);
    return 0;
}

int network_client_send_spell_choice(NetworkClient *nc, uint32_t spell_id)
{
    if (nc->offer_count <= 0) return -1;

    nc->offer_count--;
    memmove(&nc->offers[0], &nc->offers[1], nc->offer_count * sizeof(nc->offers[0]));

    if (nc->peer == NULL) return -1;
    SpellChoicePacket choice = {
        .type = PACKET_SPELL_CHOICE,
        .player_id = nc->player_id,
        .spells = {spell_id},
    };
    ENetPacket *packet = enet_packet_create(&choice, sizeof(choice), ENET_PACKET_FLAG_RELIABLE);
    if (packet == NULL) return -1;
    if (enet_peer_send(nc->peer, 0, packet) < 0) {
        enet_packet_destroy(packet);
        return -1;
    }
    enet_host_flush(nc->host);
    return 0;
}
