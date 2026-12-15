
#include "world.h"

#include "game_config.h"
#include "spell.h"

#include <raylib.h>
#include <stddef.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

void world_init(World *world)
{
    *world = (World){0};
    world->next_entity_id = 1;
    map_init(&world->map, MAP_DEFAULT_SEED);
    world->enemy_spawn_timer = ENEMY_SPAWN_INTERVAL_START;
}

Player *world_add_player(World *world)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (world->players[i].id == 0) {
            Player *player = &world->players[i];
            InventoryPacket *inventory = &world->inventories[i];

            player_init(player,inventory,
                        world->next_entity_id++
            );

            spell_init(player, &world->spells[i]);


            player->pos = (Vector2){
                PLAYER_SPAWN_X + i * PLAYER_SPAWN_SPACING,
                PLAYER_SPAWN_Y
            };
            player->speed = PLAYER_SPEED;
            return player;
        }
    }

    return NULL;
}

Player *world_find_player(World *world, uint32_t id)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
        Player *player = &world->players[i];

        if (player->id == id)
            return player;
    }

    return NULL;
}

InventoryPacket *world_player_inventory(World *world, uint32_t id)
{
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (world->players[i].id == id)
            return &world->inventories[i];

    return NULL;
}

void world_spawn_xp_orb(World *world, Vector2 pos, uint32_t xp)
{
    for (int i = 0; i < MAX_XP_ORBS; i++) {
        if (world->xp_orbs[i].id == 0) { /* case disponible */
            XpOrb *orb = &world->xp_orbs[i];
            orb->id = world->next_entity_id++;
            orb->pos = pos;
            orb->xp = xp;
            return;
        }
    }
}

void world_remove(World *world, uint32_t id)
{
    Player *player = world_find_player(world, id);
    if (player != NULL) {
        *player = (Player){0};

    }

    Enemy *enemy = world_find_enemy(world, id);
    if (enemy != NULL) {
        *enemy = (Enemy){0};
    }
        return;
}

Enemy *world_add_enemy(World *world, EnemyType type)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (world->enemies[i].id == 0) { /* case disponible : slot remis à 0 */
            Enemy *enemy = &world->enemies[i];
            enemy_init(enemy, world->next_entity_id++, type);
            enemy->pos = (Vector2){
                ENEMY_SPAWN_X + i * 48.0f,
                ENEMY_SPAWN_Y
            };
            return enemy;
        }
    }

    return NULL;
}

Enemy *world_find_enemy(World *world, uint32_t id)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *enemy = &world->enemies[i];

        if (enemy->id == id) /* id >= 1 : une case vide (id == 0) ne matche jamais */
            return enemy;
    }

    return NULL;
}

Enemy *world_find_closest_enemy(World *world, Vector2 position)
{
    Enemy *closest = NULL;
    float closest_distance = 0.0f;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *enemy = &world->enemies[i];
        if (!enemy->active)
            continue;

        float dx = enemy->pos.x - position.x;
        float dy = enemy->pos.y - position.y;
        float distance = dx * dx + dy * dy;

        if (closest == NULL || distance < closest_distance) {
            closest = enemy;
            closest_distance = distance;
        }
    }

    return closest;
}

bool world_is_dead(uint32_t health)
{
    return health == 0;
}

void world_apply_damage(uint32_t *health, uint32_t damage)
{
    if (health == NULL)
        return;

    *health = damage >= *health ? 0 : *health - damage;
}

void world_despawn_dead(World *world)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
        Player *player = &world->players[i];
        if (player->id != 0 && world_is_dead(player->health))
            world_remove(world, player->id);
    }

    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *enemy = &world->enemies[i];
        if (enemy->id != 0 && world_is_dead(enemy->health)) {
            /* Drop d'xp à la mort d'un ennemi : valeur aléatoire entre 0 et 2
               (0 = aucune boule). */
            uint32_t xp = (uint32_t)rand() % 3;
            if (xp > 0)
                world_spawn_xp_orb(world, enemy->pos, xp);
            world_remove(world, enemy->id);
        }
    }
}

static Player *world_find_closest_player(World *world, Vector2 position)
{
    Player *closest = NULL;
    float closest_distance = 0.0f;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        Player *player = &world->players[i];
        if (!player->active)
            continue;

        float dx = player->pos.x - position.x;
        float dy = player->pos.y - position.y;
        float distance = dx * dx + dy * dy;

        if (closest == NULL || distance < closest_distance) {
            closest = player;
            closest_distance = distance;
        }
    }

    return closest;
}

static void world_spawn_enemies(World *world, float dt)
{
    Player *players[MAX_PLAYERS];
    int player_count = 0;
    int enemy_count = 0;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (world->players[i].active && !world_is_dead(world->players[i].health))
            players[player_count++] = &world->players[i];
    }
    if (player_count == 0)
        return;

    for (int i = 0; i < MAX_ENEMIES; i++)
        if (world->enemies[i].active)
            enemy_count++;

    world->survival_time += dt;
    world->enemy_spawn_timer -= dt;
    if (world->enemy_spawn_timer > 0.0f)
        return;

    float interval = fmaxf(ENEMY_SPAWN_INTERVAL_MIN,
                           ENEMY_SPAWN_INTERVAL_START -
                           world->survival_time * ENEMY_SPAWN_ACCELERATION);
    world->enemy_spawn_timer = interval;
    if (enemy_count >= MAX_ENEMIES)
        return;

    Player *player = players[rand() % player_count];
    for (int attempt = 0; attempt < 24; attempt++) {
        float angle = (float)rand() / RAND_MAX * 6.2831853f;
        float distance = ENEMY_SPAWN_DISTANCE_MIN +
            (float)rand() / RAND_MAX * (ENEMY_SPAWN_DISTANCE_MAX - ENEMY_SPAWN_DISTANCE_MIN);
        Vector2 pos = { player->pos.x + cosf(angle) * distance,
                        player->pos.y + sinf(angle) * distance };
        if (map_collides_circle(&world->map, pos.x, pos.y, ENEMY_RADIUS))
            continue;

        bool too_close = false;
        for (int i = 0; i < player_count; i++) {
            float dx = pos.x - players[i]->pos.x;
            float dy = pos.y - players[i]->pos.y;
            if (dx * dx + dy * dy < ENEMY_SPAWN_DISTANCE_MIN * ENEMY_SPAWN_DISTANCE_MIN) {
                too_close = true;
                break;
            }
        }
        if (too_close)
            continue;

        for (int i = 0; i < MAX_ENEMIES; i++) {
            Enemy *other = &world->enemies[i];
            if (!other->active)
                continue;
            float dx = pos.x - other->pos.x;
            float dy = pos.y - other->pos.y;
            if (dx * dx + dy * dy < 4.0f * ENEMY_RADIUS * ENEMY_RADIUS) {
                too_close = true;
                break;
            }
        }
        if (too_close)
            continue;

        int roll = rand() % 100;
        EnemyType type = ENEMY_TYPE_SKELETON;
        if (world->survival_time >= 120.0f && roll < 20)
            type = ENEMY_TYPE_MINOTAUR;
        else if (world->survival_time >= 30.0f && roll < 55)
            type = ENEMY_TYPE_BAT;

        Enemy *enemy = world_add_enemy(world, type);
        if (enemy != NULL)
            enemy->pos = pos;
        return;
    }
}
/* Separate overlapping enemies after movement while respecting map walls. */
static void world_resolve_enemy_collisions(World *world)
{
    const float diameter = 2.0f * ENEMY_RADIUS;

    for (int pass = 0; pass < 8; pass++) {
        for (int i = 0; i < MAX_ENEMIES; i++) {
            Enemy *a = &world->enemies[i];
            if (!a->active || world_is_dead(a->health))
                continue;

            for (int j = i + 1; j < MAX_ENEMIES; j++) {
                Enemy *b = &world->enemies[j];
                if (!b->active || world_is_dead(b->health))
                    continue;

                float dx = b->pos.x - a->pos.x;
                float dy = b->pos.y - a->pos.y;
                float distance_squared = dx * dx + dy * dy;
                if (!isfinite(distance_squared) || distance_squared >= diameter * diameter)
                    continue;
                float distance = sqrtf(distance_squared);

                /* Give coincident enemies a stable direction. */
                float nx = distance > 0.0001f ? dx / distance : 1.0f;
                float ny = distance > 0.0001f ? dy / distance : 0.0f;
                float overlap = diameter - distance;
                Vector2 old_a = a->pos;
                Vector2 old_b = b->pos;

                map_move_circle(&world->map, &a->pos.x, &a->pos.y,
                                -nx * overlap * 0.5f, -ny * overlap * 0.5f,
                                ENEMY_RADIUS);
                map_move_circle(&world->map, &b->pos.x, &b->pos.y,
                                nx * overlap * 0.5f, ny * overlap * 0.5f,
                                ENEMY_RADIUS);

                /* If a wall blocked one side, give the remaining space to the other. */
                float moved_a = (old_a.x - a->pos.x) * nx + (old_a.y - a->pos.y) * ny;
                float moved_b = (b->pos.x - old_b.x) * nx + (b->pos.y - old_b.y) * ny;
                float remaining = fmaxf(0.0f, overlap - moved_a - moved_b);
                map_move_circle(&world->map, &a->pos.x, &a->pos.y,
                                -nx * remaining, -ny * remaining, ENEMY_RADIUS);
                moved_a = (old_a.x - a->pos.x) * nx + (old_a.y - a->pos.y) * ny;
                remaining = fmaxf(0.0f, overlap - moved_a - moved_b);
                map_move_circle(&world->map, &b->pos.x, &b->pos.y,
                                nx * remaining, ny * remaining, ENEMY_RADIUS);
            }
        }
    }
}
void world_update(World *world, float dt)
{
    if (!isfinite(dt) || dt <= 0.0f)
        return;
    world_despawn_dead(world);
    world_spawn_enemies(world, dt);
    for (int i = 0; i < MAX_PLAYERS; i++) {
        Player *player = &world->players[i];
        if (!player->active)
            continue;

        Player next = *player;
        float dx = player->input_x;
        float dy = player->input_y;
        float length = sqrtf(dx * dx + dy * dy);
        next.speed *= dt / fmaxf(1.0f, length);
        player_update(&next);
        map_move_circle(&world->map, &player->pos.x, &player->pos.y,
                        next.pos.x - player->pos.x,
                        next.pos.y - player->pos.y, PLAYER_RADIUS);

        // Ramassage des boules d'xp : le joueur qui touche une boule gagne son xp.
        for (int j = 0; j < MAX_XP_ORBS; j++) {
            XpOrb *orb = &world->xp_orbs[j];
            if (orb->id == 0)
                continue;
            float ox = orb->pos.x - player->pos.x;
            float oy = orb->pos.y - player->pos.y;
            if (ox * ox + oy * oy <= XP_ORB_PICKUP_RADIUS * XP_ORB_PICKUP_RADIUS) {
                player->xp += orb->xp;
                printf("Joueur %u ramasse une boule de %u xp\n", player->id, orb->xp);
                orb->id = 0; /* la boule disparait, case disponible */
            }
        }

        // Attaque automatique : lancée dès que le cooldown est prêt,
        // puis le spell actif du joueur avance vers sa cible.
        if (world->attack_cooldown[i] > 0.0f) {
            world->attack_cooldown[i] -= dt;
        } else {
            spell_cast(world, player, &world->spells[i]);
            world->attack_cooldown[i] = (float)world->spells[i].cooldown;
        }

        if (!world_is_dead(world->spells[i].health))
            spell_update(world, &world->spells[i], dt);
    }

    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *enemy = &world->enemies[i];
        if (!enemy->active)
            continue;

        Player *target = world_find_closest_player(world, enemy->pos);
        if (target == NULL)
            continue;

        float dx = target->pos.x - enemy->pos.x;
        float dy = target->pos.y - enemy->pos.y;
        float distance = sqrtf(dx * dx + dy * dy);
        if (!isfinite(distance) || distance <= 0.0f)
            continue;

        map_move_circle(&world->map,
                        &enemy->pos.x,
                        &enemy->pos.y,
                        dx / distance * enemy->speed * dt,
                        dy / distance * enemy->speed * dt,
                        ENEMY_RADIUS);
    }

    world_resolve_enemy_collisions(world);

    // Despawn centralisé : toute entité à 0 pv est retirée de la map.
    world_despawn_dead(world);
}
