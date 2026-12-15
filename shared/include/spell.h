#ifndef SPELL_H
#define SPELL_H

#include <raylib.h>
#include <stdint.h>
#include <uchar.h>

typedef struct {
    uint32_t id;

    char16_t name[16];

    uint32_t velocity;
    Vector2 pos;
    Vector2 dir; /* direction normalisée, fixée au lancer : trajectoire en ligne droite */

    uint32_t health;
    uint32_t level;

    uint32_t damage;
    uint32_t damage_seconds;

    uint32_t cooldown;

    float lifetime; /* temps de vie restant (s) : à 0 la flèche disparait */
} Spell;

#endif
