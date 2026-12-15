#ifndef NETWORK_CLIENT_H
#define NETWORK_CLIENT_H

#include <enet/enet.h>
#include <stdbool.h>
#include "game_config.h"
#include "protocol.h"

/* Nombre de sorts proposes a chaque level up (taille de SpellChoicePacket.spells). */
#define SPELL_CHOICES (sizeof(((SpellChoicePacket *)0)->spells) / sizeof(uint32_t))

/* Plusieurs level up peuvent arriver d'un coup : on les garde en file. */
#define LEVELUP_QUEUE_SIZE 8

/* Une offre de level up : le niveau atteint et les sorts proposes par le serveur. */
typedef struct {
    uint32_t level;                  /* recu dans PACKET_LEVEL_UP */
    uint32_t spells[SPELL_CHOICES];  /* recu dans PACKET_SPELL_CHOICE (0 = vide) */
} LevelUpOffer;

typedef struct
{
    uint32_t player_id;
    PlayerStatePacket players[MAX_PLAYERS];
    EnemyStatePacket enemies[MAX_ENEMIES];

    /* Level up : PACKET_LEVEL_UP donne le niveau, PACKET_SPELL_CHOICE les sorts. */
    uint32_t last_level;                     /* dernier niveau annonce */
    LevelUpOffer offers[LEVELUP_QUEUE_SIZE]; /* offers[0] = offre affichee */
    int offer_count;                         /* 0 = aucun choix en attente */

    /* Sorts possedes et leur niveau (PACKET_INVENTORY), si le serveur l'envoie. */
    InventoryPacket inventory;
    bool has_inventory;

    /* Etats des sorts actifs recus (PACKET_SPELL_STATE).
       Une case par (joueur, fleche) : index = joueur * MAX_ARROWS_PER_PLAYER + arrow_index. */
    SpellStatePacket spells[MAX_PLAYERS * MAX_ARROWS_PER_PLAYER];

    /* Boules d'xp presentes sur la map (PACKET_XP_ORB). */
    XpOrbStatePacket xp_orbs[MAX_XP_ORBS];
    ENetHost *host;
    ENetPeer *peer; /* NULL si pas connecte */
} NetworkClient;

/* Cree le host et tente de se connecter au serveur.
   Retourne 0 si connecte, -1 sinon (le host est conserve pour reessayer). */
int network_client_connect(NetworkClient *nc, const char *address, uint16_t port);

/* Envoie un paquet texte sur le canal 0. */
int network_client_send(NetworkClient *nc, const char *msg);

/* A appeler a chaque frame : traite les evenements ENet (reception, deconnexion).
   Retourne 1 si un paquet a ete recu, 0 sinon, -1 si deconnecte. */
int network_client_poll(NetworkClient *nc);

int network_client_send_input(NetworkClient *nc, int8_t x, int8_t y);

/* Envoie le sort choisi (SpellChoicePacket, spells[0] = sort choisi) et retire
   l'offre affichee de la file. Retourne -1 si hors ligne ou si rien n'est en attente. */
int network_client_send_spell_choice(NetworkClient *nc, uint32_t spell_id);

/* Deconnecte proprement et detruit le host. */
void network_client_disconnect(NetworkClient *nc);

#endif
