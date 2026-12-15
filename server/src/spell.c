#include "spell.h"
#include "enemy.h"
#include "world.h"
#include <raylib.h>
#include <raymath.h>
#include <stddef.h>

void spell_init(Player *player, Spell *spell) {
    *spell = (Spell) {
        .id = 0,
        .name = {'T','E','S','T'},
        .velocity = SPELL_VELOCITY,
        .cooldown = 2,
        .damage = 10,
        .health = 0, /* inactif : aucune flèche tant que spell_cast n'est pas appelé */
        .pos = player->pos,
        .dir = {0.0f, 0.0f},
        .level = 1,
        .lifetime = 0.0f
    };
}

void spell_cast(World *world, Player *player, Spell *spell) {
    spell_init(player, spell);
    spell->id = player->id;
    spell->health = 1;

    /* A = position du lanceur, B = position de la cible au moment du lancer.
       La direction est calculée une seule fois : la flèche ira droit vers B,
       sans poursuivre l'ennemi s'il bouge. */
    Vector2 a = player->pos;
    Enemy *target = world_find_closest_enemy(world, a);
    Vector2 b = target != NULL ? target->pos : (Vector2){a.x + 1.0f, a.y};

    Vector2 d = Vector2Subtract(b, a);
    float len = Vector2Length(d);
    spell->dir = len > 0.0f ? Vector2Scale(d, 1.0f / len) : (Vector2){1.0f, 0.0f};
    spell->lifetime = SPELL_LIFETIME;
}

Enemy target_spell(World *world, Spell *spell) {
    Enemy *target = world_find_closest_enemy(world, spell->pos);

    if (target == NULL)
        return (Enemy){0};

    return *target;
}

void spell_update(World *world, Spell *spell, float dt) {
    if (world_is_dead(spell->health))
        return;

    spell->lifetime -= dt;
    if (spell->lifetime <= 0.0f) {
        spell->health = 0;
        return;
    }

    spell->pos = Vector2Add(
        spell->pos,
        Vector2Scale(spell->dir, (float)spell->velocity * dt)
    );

    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *enemy = &world->enemies[i];
        if (enemy->id == 0)
            continue;

        float dx = enemy->pos.x - spell->pos.x;
        float dy = enemy->pos.y - spell->pos.y;
        if (dx * dx + dy * dy <= ENEMY_RADIUS * ENEMY_RADIUS) {
            world_apply_damage(&enemy->health, spell->damage);
            spell->health = 0;
            return;
        }
    }
}
