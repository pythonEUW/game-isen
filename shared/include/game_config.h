#ifndef GAME_CONFIG_H
#define GAME_CONFIG_H

#define GAME_TICK_RATE 30

#define PLAYER_SPEED 200.0f
#define PLAYER_SPAWN_X 100.0f
#define PLAYER_SPAWN_Y 100.0f
#define PLAYER_SPAWN_SPACING 48.0f

#define MAX_ENEMIES 256
#define ENEMY_SPEED 80.0f
#define ENEMY_HEALTH 100
#define ENEMY_RADIUS 12.0f
#define ENEMY_SPAWN_X 300.0f
#define ENEMY_SPAWN_Y 200.0f

#define SPELL_VELOCITY 300
#define SPELL_LIFETIME 2.0f

#define MAX_XP_ORBS 32
#define XP_ORB_RADIUS 8.0f         /* rayon d'affichage de la boule d'xp */
#define XP_ORB_PICKUP_RADIUS 20.0f /* distance joueur/boule déclenchant le ramassage */
/* Progressive enemy spawning, in seconds and world units. */
#define ENEMY_SPAWN_INTERVAL_START 2.0f
#define ENEMY_SPAWN_INTERVAL_MIN 0.35f
#define ENEMY_SPAWN_ACCELERATION 0.005f
#define ENEMY_SPAWN_DISTANCE_MIN 300.0f
#define ENEMY_SPAWN_DISTANCE_MAX 450.0f

#endif
