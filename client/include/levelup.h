#ifndef LEVELUP_H
#define LEVELUP_H

#include <stdint.h>
#include <raylib.h>
#include "network_client.h"

/* Nombre de niveaux de rarete (un cadre de couleur par niveau). */
#define CARD_LEVELS 8

/* Nombre de sorts differents dont on retient le niveau localement. */
#define LEVELUP_TRACKED_SPELLS 32

/* Bandeau de choix de sort affiche en bas de l'ecran a chaque level up.
 * Non bloquant : le joueur continue a se deplacer pendant le choix.
 * Les sorts proposes viennent du serveur (PACKET_SPELL_CHOICE). La couleur du
 * cadre depend du niveau que le sort aura si on le prend : niveau 1 (pierre)
 * pour un nouveau sort, niveau 2 (vert) s'il est deja possede, etc. */
typedef struct {
    int selected; /* carte survolee a la souris (-1 si aucune) */

    /* Niveaux connus localement, utilises tant que le serveur n'envoie pas
     * PACKET_INVENTORY. */
    struct { uint32_t spell_id; uint32_t level; } owned[LEVELUP_TRACKED_SPELLS];
    int owned_count;

    bool loaded;
    Texture2D frames[CARD_LEVELS];        /* cadres simples, niveaux 1..8 */
    Texture2D frames_ornate[CARD_LEVELS]; /* cadres ornes, niveaux 9..16 */
    Texture2D badges[CARD_LEVELS];        /* chevron de niveau, meme couleur */
    Texture2D digits[9];
    Texture2D art_border;
    Texture2D text_plate;
    Texture2D icon_unknown;               /* sort absent du catalogue */
    Texture2D icons[LEVELUP_TRACKED_SPELLS]; /* une icone par sort du catalogue */
} LevelUpScreen;

/* Charge les sprites (apres InitWindow). En cas d'echec, dessin de secours. */
void levelup_load(LevelUpScreen *screen);
void levelup_unload(LevelUpScreen *screen);

/* Touches 1/2/3 ou clic souris. Retourne l'index de la carte validee, ou -1.
 * Les sorts a 0 (emplacement vide) ne sont pas selectionnables. */
int levelup_update(LevelUpScreen *screen, const uint32_t spells[SPELL_CHOICES]);

/* A appeler quand un sort est choisi : son niveau local augmente de 1. */
void levelup_on_pick(LevelUpScreen *screen, uint32_t spell_id);

/* Dessine les cartes en bas, en coordonnees ecran (apres EndMode2D).
 * inventory : inventaire envoye par le serveur, ou NULL s'il n'y en a pas. */
void levelup_draw(const LevelUpScreen *screen, uint32_t level,
                  const uint32_t spells[SPELL_CHOICES],
                  const InventoryPacket *inventory);

/* Nom d'un sort (catalogue client), pour les logs. */
const char *levelup_spell_name(uint32_t spell_id);

/* Remplit spells avec des sorts du catalogue au hasard (test hors ligne, F1). */
void levelup_roll_debug_offer(uint32_t spells[SPELL_CHOICES]);

#endif
