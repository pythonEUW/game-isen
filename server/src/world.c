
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
    world->wave_number = 0;
    world->wave_timer = WAVE_DELAY_FIRST;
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

            spell_init(player, &world->spells[i][0]);
            for (int a = 1; a < MAX_ARROWS_PER_PLAYER; a++)
                world->spells[i][a] = world->spells[i][0];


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
            /* Drop d'xp a la mort d'un ennemi : valeur de base selon le type
               (game_config.h) + bonus aleatoire, reparti en 1..3 boules. */
            uint32_t base_xp;
            switch (enemy->type) {
                case ENEMY_TYPE_BAT:      base_xp = XP_DROP_BAT;      break;
                case ENEMY_TYPE_MINOTAUR: base_xp = XP_DROP_MINOTAUR; break;
                case ENEMY_TYPE_TROLL:    base_xp = XP_DROP_TROLL;    break;
                case ENEMY_TYPE_SKELETON:
                default:                  base_xp = XP_DROP_SKELETON; break;
            }
            uint32_t xp = base_xp + (uint32_t)rand() % (XP_DROP_BONUS_MAX + 1);
            int orb_count = XP_DROP_ORB_COUNT_MIN +
                rand() % (XP_DROP_ORB_COUNT_MAX - XP_DROP_ORB_COUNT_MIN + 1);
            for (int o = 0; o < orb_count; o++) {
                Vector2 jitter = {
                    ((float)rand() / RAND_MAX - 0.5f) * 24.0f,
                    ((float)rand() / RAND_MAX - 0.5f) * 24.0f
                };
                uint32_t share = xp / orb_count + (o == 0 ? xp % orb_count : 0);
                if (share > 0)
                    world_spawn_xp_orb(world, (Vector2){enemy->pos.x + jitter.x, enemy->pos.y + jitter.y}, share);
            }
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

/* Trouve une position de spawn aleatoire sur la map : pas dans un mur,
   pas trop pres d'un joueur, pas trop pres d'un autre ennemi. */
static bool world_find_spawn_pos(World *world, Player **players,
                                 int player_count, Vector2 *out)
{
    for (int attempt = 0; attempt < 40; attempt++) {
        float px = SPAWN_MARGIN_TILES * TILE_SIZE +
            (float)rand() / RAND_MAX * (MAP_WIDTH * TILE_SIZE - 2 * SPAWN_MARGIN_TILES * TILE_SIZE);
        float py = SPAWN_MARGIN_TILES * TILE_SIZE +
            (float)rand() / RAND_MAX * (MAP_HEIGHT * TILE_SIZE - 2 * SPAWN_MARGIN_TILES * TILE_SIZE);
        Vector2 pos = {px, py};

        if (map_collides_circle(&world->map, pos.x, pos.y, ENEMY_RADIUS))
            continue;

        /* Pas trop pres d'un joueur. */
        bool too_close = false;
        for (int i = 0; i < player_count; i++) {
            float dx = pos.x - players[i]->pos.x;
            float dy = pos.y - players[i]->pos.y;
            if (dx * dx + dy * dy < SPAWN_MIN_DIST_PLAYER * SPAWN_MIN_DIST_PLAYER) {
                too_close = true;
                break;
            }
        }
        if (too_close)
            continue;

        /* Pas trop pres d'un autre ennemi (evite les stacks). */
        for (int i = 0; i < MAX_ENEMIES; i++) {
            Enemy *other = &world->enemies[i];
            if (!other->active)
                continue;
            float dx = pos.x - other->pos.x;
            float dy = pos.y - other->pos.y;
            if (dx * dx + dy * dy < SPAWN_MIN_DIST_ENEMY * SPAWN_MIN_DIST_ENEMY) {
                too_close = true;
                break;
            }
        }
        if (too_close)
            continue;

        *out = pos;
        return true;
    }
    return false;
}

/* Spawne une vague d'ennemis : toutes les WAVE_DELAY secondes, un groupe de
   WAVE_BASE_COUNT + wave_number * WAVE_COUNT_PER_WAVE ennemis apparait autour
   des joueurs. Le type d'ennemi depend de la vague (bats a partir de la vague 3,
   minotaures a partir de la vague 6). */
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
    world->wave_timer -= dt;
    if (world->wave_timer > 0.0f)
        return;

    /* Nouvelle vague ! */
    world->wave_timer = WAVE_DELAY;
    world->wave_number++;
    int count = WAVE_BASE_COUNT + (world->wave_number - 1) * WAVE_COUNT_PER_WAVE;
    printf("=== Vague %d : %d ennemis ===\n", world->wave_number, count);

    for (int e = 0; e < count; e++) {
        if (enemy_count >= MAX_ENEMIES)
            break;

        Vector2 pos;
        if (!world_find_spawn_pos(world, players, player_count, &pos))
            continue;

        /* Type selon la vague :
           - vagues 1-2 : que des chauves-souris (rapides, difficiles a fuir)
           - a partir de MINOTAUR_FROM_WAVE : 1 minotaure possible (chance %)
           - a partir de la vague 6 : minotaures plus frequents (25%)
           - toutes les BOSS_WAVE_EVERY vagues : le 1er ennemi est un boss Troll. */
        int roll = rand() % 100;
        EnemyType type = ENEMY_TYPE_BAT;
        if (world->wave_number % BOSS_WAVE_EVERY == 0 && e == 0)
            type = ENEMY_TYPE_TROLL;
        else if (world->wave_number >= 6 && roll < 25)
            type = ENEMY_TYPE_MINOTAUR;
        else if (world->wave_number >= MINOTAUR_FROM_WAVE && roll < MINOTAUR_CHANCE)
            type = ENEMY_TYPE_MINOTAUR;
        else if (world->wave_number >= 4)
            type = (roll < 40) ? ENEMY_TYPE_SKELETON : ENEMY_TYPE_BAT;

        Enemy *enemy = world_add_enemy(world, type);
        if (enemy != NULL) {
            enemy->pos = pos;
            enemy_count++;
        }
    }
}
/* Separate overlapping enemies after movement while respecting map walls. */
static void world_resolve_enemy_collisions(World *world)
{
    const float diameter = 2.0f * ENEMY_RADIUS + 16.0f; /* marge anti-stack */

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

        InventoryPacket *inv = &world->inventories[i];

        /* Vitesse de deplacement effective (Bottes legeres). */
        float effective_speed = player_move_speed(inv);

        Player next = *player;
        float dx = player->input_x;
        float dy = player->input_y;
        float length = sqrtf(dx * dx + dy * dy);
        next.speed = effective_speed * dt / fmaxf(1.0f, length);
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

        /* Attaque automatique : cooldown reduit par le sort Rafale.
           Tir multiple : spell_cast remplit toutes les fleches d'un coup.
           Si aucun ennemi n'est present, spell_cast retourne 0 et on ne
           remet pas le cooldown (on reessaie au prochain tick). */
        if (world->attack_cooldown[i] > 0.0f) {
            world->attack_cooldown[i] -= dt;
        } else {
            /* Reset toutes les fleches precedentes avant le nouveau tir. */
            for (int a = 0; a < MAX_ARROWS_PER_PLAYER; a++)
                world->spells[i][a].health = 0;
            int fired = spell_cast(world, player, world->spells[i], inv);
            if (fired > 0)
                world->attack_cooldown[i] = player_attack_cooldown(inv);
        }

        /* Mise a jour de chaque fleche active. */
        for (int a = 0; a < MAX_ARROWS_PER_PLAYER; a++)
            if (!world_is_dead(world->spells[i][a].health))
                spell_update(world, &world->spells[i][a], dt);
    }

    /* Ennemis : deplacement vers un joueur cible + attaques au corps a corps.
       Chaque ennemi cible un joueur different (repartition par index) pour
       eviter que toute la vague converge sur le meme joueur. */
    int alive_players = 0;
    for (int p = 0; p < MAX_PLAYERS; p++)
        if (world->players[p].active && !world_is_dead(world->players[p].health))
            alive_players++;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *enemy = &world->enemies[i];
        if (!enemy->active || world_is_dead(enemy->health))
            continue;

        /* Cible : joueur reparti par index d'ennemi (i % alive_players). */
        Player *target = NULL;
        if (alive_players > 0) {
            int target_idx = i % alive_players;
            int seen = 0;
            for (int p = 0; p < MAX_PLAYERS; p++) {
                if (world->players[p].active && !world_is_dead(world->players[p].health)) {
                    if (seen == target_idx) { target = &world->players[p]; break; }
                    seen++;
                }
            }
        }
        if (target == NULL)
            target = world_find_closest_player(world, enemy->pos);
        if (target == NULL)
            continue;

        float dx = target->pos.x - enemy->pos.x;
        float dy = target->pos.y - enemy->pos.y;
        float distance = sqrtf(dx * dx + dy * dy);
        if (!isfinite(distance) || distance <= 0.0f)
            continue;

        float touch_range = ENEMY_RADIUS + PLAYER_RADIUS + ENEMY_ATTACK_RANGE;

        if (distance <= touch_range) {
            /* Corps a corps : l'ennemi attaque avec son cooldown. */
            if (world->enemy_attack_cooldown[i] <= 0.0f) {
                uint32_t dmg;
                switch (enemy->type) {
                    case ENEMY_TYPE_BAT:      dmg = ENEMY_DAMAGE_BAT;      break;
                    case ENEMY_TYPE_MINOTAUR: dmg = ENEMY_DAMAGE_MINOTAUR; break;
                    case ENEMY_TYPE_TROLL:    dmg = ENEMY_DAMAGE_TROLL;    break;
                    case ENEMY_TYPE_SKELETON:
                    default:                  dmg = ENEMY_DAMAGE_SKELETON; break;
                }
                world_apply_damage(&target->health, dmg);
                world->enemy_attack_cooldown[i] = ENEMY_ATTACK_COOLDOWN;
                printf("Ennemi %u (type %d) frappe joueur %u : -%u pv (reste %u)\n",
                       enemy->id, enemy->type, target->id, dmg, target->health);
            }
        } else {
            /* Deplacement vers le joueur. */
            map_move_circle(&world->map,
                            &enemy->pos.x,
                            &enemy->pos.y,
                            dx / distance * enemy->speed * dt,
                            dy / distance * enemy->speed * dt,
                            ENEMY_RADIUS);
        }

        if (world->enemy_attack_cooldown[i] > 0.0f)
            world->enemy_attack_cooldown[i] -= dt;
    }

    world_resolve_enemy_collisions(world);

    // Despawn centralisé : toute entité à 0 pv est retirée de la map.
    world_despawn_dead(world);
}
