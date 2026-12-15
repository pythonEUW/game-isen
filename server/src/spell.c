#include "spell.h"
#include "enemy.h"
#include "world.h"
#include "game_config.h"
#include <raylib.h>
#include <raymath.h>
#include <stddef.h>
#include <math.h>

/* ------------------------------------------------------------------ */
/* Helpers : lecture de l'inventaire                                    */
/* ------------------------------------------------------------------ */

uint32_t inventory_spell_level(const InventoryPacket *inv, uint32_t spell_id)
{
    if (inv == NULL)
        return 0;
    for (uint32_t i = 0; i < inv->count && i < MAX_SPELLS; i++)
        if (inv->slots[i].spell_id == spell_id)
            return inv->slots[i].level + 1; /* level stocke = niveau-1 */
    return 0;
}

float player_attack_cooldown(const InventoryPacket *inv)
{
    uint32_t lvl = inventory_spell_level(inv, SPELL_ATTACK_SPEED);
    float cd = ARROW_COOLDOWN_BASE;
    for (uint32_t i = 0; i < lvl; i++)
        cd *= (1.0f - ATTACK_SPEED_REDUCTION_PER_LEVEL);
    return cd > 0.1f ? cd : 0.1f; /* plancher anti-spam */
}

uint32_t player_arrow_damage(const InventoryPacket *inv)
{
    uint32_t lvl = inventory_spell_level(inv, SPELL_DAMAGE_UP);
    return ARROW_DAMAGE_BASE + lvl * DAMAGE_BONUS_PER_LEVEL;
}

float player_move_speed(const InventoryPacket *inv)
{
    uint32_t lvl = inventory_spell_level(inv, SPELL_MOVE_SPEED);
    return PLAYER_SPEED + lvl * MOVE_SPEED_BONUS_PER_LEVEL;
}

int player_arrow_count(const InventoryPacket *inv)
{
    uint32_t lvl = inventory_spell_level(inv, SPELL_MULTI_ARROW);
    if (lvl <= 0) return 1;       /* pas de sort = 1 fleche */
    if (lvl == 1) return 1;       /* niveau 1 = 1 fleche (base) */
    if (lvl == 2) return 2;       /* niveau 2 = 2 fleches paralleles */
    return MAX_ARROWS_PER_PLAYER; /* niveau 3+ = cone de 3 fleches */
}

/* ------------------------------------------------------------------ */
/* Initialisation / cast / update                                       */
/* ------------------------------------------------------------------ */

void spell_init(Player *player, Spell *spell)
{
    *spell = (Spell) {
        .id = 0,
        .name = {'T','E','S','T'},
        .velocity = SPELL_VELOCITY,
        .cooldown = 2,
        .damage = 10,
        .health = 0, /* inactif : aucune fleche tant que spell_cast n'est pas appele */
        .pos = player->pos,
        .dir = {0.0f, 0.0f},
        .level = 1,
        .lifetime = 0.0f
    };
}

/* Cree une fleche individuelle avec une direction donnee. */
static void make_arrow(Spell *s, Player *player, Vector2 dir, uint32_t damage)
{
    spell_init(player, s);
    s->id = player->id;
    s->health = 1;
    s->dir = dir;
    s->damage = damage;
    s->pos = player->pos;
    s->lifetime = SPELL_LIFETIME;
}

int spell_cast(World *world, Player *player, Spell *spells_out, const InventoryPacket *inv)
{
    /* Cible : ennemi le plus proche au moment du lancer.
       Sans ennemi actif, on ne tire pas (pas de fleche dans le vide). */
    Vector2 a = player->pos;
    Enemy *target = world_find_closest_enemy(world, a);
    if (target == NULL)
        return 0;

    int count = player_arrow_count(inv);
    uint32_t damage = player_arrow_damage(inv);

    Vector2 b = target->pos;

    Vector2 d = Vector2Subtract(b, a);
    float len = Vector2Length(d);
    Vector2 base_dir = len > 0.0f ? Vector2Scale(d, 1.0f / len) : (Vector2){1.0f, 0.0f};
    float base_angle = atan2f(base_dir.y, base_dir.x);

    for (int i = 0; i < count && i < MAX_ARROWS_PER_PLAYER; i++) {
        Vector2 dir;
        if (count == 1) {
            dir = base_dir;
        } else if (count == 2) {
            /* 2 fleches paralleles : leger decalage perpendiculaire, meme direction */
            float perp_angle = base_angle + (i == 0 ? -0.08f : 0.08f);
            dir = (Vector2){cosf(perp_angle), sinf(perp_angle)};
            /* On garde la direction de base mais on part d'une position decalee */
            dir = base_dir;
            spells_out[i].pos.x += (i == 0 ? -4.0f : 4.0f) * -base_dir.y;
            spells_out[i].pos.y += (i == 0 ? -4.0f : 4.0f) *  base_dir.x;
        } else {
            /* Cone de 3 fleches : -spread, 0, +spread autour de la direction de base */
            float offset = (i - 1) * CONE_ARROW_SPREAD_DEG * PI / 180.0f;
            float angle = base_angle + offset;
            dir = (Vector2){cosf(angle), sinf(angle)};
        }
        make_arrow(&spells_out[i], player, dir, damage);
        if (count == 2) {
            /* Re-appliquer le decalage apres make_arrow qui reset pos */
            spells_out[i].pos = player->pos;
            spells_out[i].pos.x += (i == 0 ? -4.0f : 4.0f) * -base_dir.y;
            spells_out[i].pos.y += (i == 0 ? -4.0f : 4.0f) *  base_dir.x;
        }
    }
    return count;
}

Enemy target_spell(World *world, Spell *spell)
{
    Enemy *target = world_find_closest_enemy(world, spell->pos);

    if (target == NULL)
        return (Enemy){0};

    return *target;
}

void spell_update(World *world, Spell *spell, float dt)
{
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
