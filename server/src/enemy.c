#include "enemy.h"

#include "game_config.h"

void enemy_init(Enemy *enemy, uint32_t id, EnemyType type)
{
    *enemy = (Enemy){0};
    enemy->id = id;
    enemy->type = type;
    enemy->level = 1;
    enemy->active = true;

    switch (type) {
        case ENEMY_TYPE_BAT:
            enemy->speed = 180.0f;
            enemy->health = 40;
            break;
        case ENEMY_TYPE_TROLL:
            enemy->speed = 75.0f;   /* boss : rapide et resistant */
            enemy->health = 500;
            enemy->level = 5;       /* niveau affiche = boss */
            break;
        case ENEMY_TYPE_MINOTAUR:
            enemy->speed = 90.0f;
            enemy->health = 180;
            break;
        case ENEMY_TYPE_SKELETON:
        default:
            enemy->speed = 140.0f;
            enemy->health = 100;
            break;
    }
}
