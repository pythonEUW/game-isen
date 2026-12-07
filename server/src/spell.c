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
        .velocity = 1,
        .cooldown = 2,
        .damage = 10,
        .health = 1,
        .pos = player->pos,
        .level = 1
    };
}

Enemy target_spell(World *world, Spell *spell) {
    Enemy *target = world_find_closest_enemy(world, spell->pos);

    if (target == NULL)
        return (Enemy){0};

    return *target;
}

void spell_update(World *world, Spell *spell) {
    if (world_is_dead(spell->health))
        return;

    Enemy *target = world_find_closest_enemy(world, spell->pos);
    if (target == NULL)
        return;

    Vector2 direction = Vector2Subtract(target->pos, spell->pos);
    float length = Vector2Length(direction);

    if (length <= ENEMY_RADIUS) {
        world_apply_damage(&target->health, spell->damage);
        world_apply_damage(&spell->health, spell->health);
        return;
    }

    spell->pos = Vector2Add(
        spell->pos,
        Vector2Scale(direction, (float)spell->velocity / length)
    );
}
