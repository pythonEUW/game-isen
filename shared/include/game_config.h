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
#define SPELL_LIFETIME 3.0f   /* portee de la fleche (3s * 300px/s = 900px) */

#define MAX_XP_ORBS 32
#define XP_ORB_RADIUS 8.0f         /* rayon d'affichage de la boule d'xp */
#define XP_ORB_PICKUP_RADIUS 40.0f /* distance joueur/boule déclenchant le ramassage */
/* Progressive enemy spawning, in seconds and world units. */
#define ENEMY_SPAWN_INTERVAL_START 2.0f
#define ENEMY_SPAWN_INTERVAL_MIN 0.35f
#define ENEMY_SPAWN_ACCELERATION 0.005f
#define ENEMY_SPAWN_DISTANCE_MIN 300.0f
#define ENEMY_SPAWN_DISTANCE_MAX 450.0f

/* --- Vagues d'ennemis --- */
#define WAVE_DELAY_FIRST 6.0f    /* delai avant la premiere vague */
#define WAVE_DELAY 25.0f         /* delai entre deux vagues */
#define WAVE_BASE_COUNT 4        /* ennemis dans la vague 1 (que des bats) */
#define WAVE_COUNT_PER_WAVE 2    /* +2 ennemis par vague supplementaire */
#define BOSS_WAVE_EVERY 5        /* un boss (Troll) spawn toutes les N vagues */
#define MINOTAUR_FROM_WAVE 3     /* 1 minotaure possible a partir de cette vague */
#define MINOTAUR_CHANCE 15       /* % de chance d'avoir un minotaure (1 max/vague) */
/* Spawn aleatoire sur toute la map (marge en tuiles depuis les bords). */
#define SPAWN_MARGIN_TILES 3
#define SPAWN_MIN_DIST_PLAYER 250.0f  /* distance min d'un joueur au spawn */
#define SPAWN_MIN_DIST_ENEMY  60.0f   /* distance min entre deux ennemis au spawn */

/* --- Drop d'XP a la mort d'un ennemi --- */
/* XP de base par type d'ennemi (ajoute un bonus aleatoire 0..XP_DROP_BONUS_MAX). */
#define XP_DROP_SKELETON  30
#define XP_DROP_BAT       20
#define XP_DROP_MINOTAUR  60
#define XP_DROP_TROLL     160
#define XP_DROP_BONUS_MAX 10     /* rand() % (ce + 1) ajoute au base */
#define XP_DROP_ORB_COUNT_MIN 2  /* nombre min de boules spawnees */
#define XP_DROP_ORB_COUNT_MAX 4  /* nombre max de boules spawnees */

/* --- IDs des sorts (level up) --- */
#define SPELL_ATTACK_SPEED  1  /* Rafale : reduit le cooldown d'attaque */
#define SPELL_MOVE_SPEED    2  /* Bottes legeres : +vitesse de deplacement */
#define SPELL_MULTI_ARROW   3  /* Tir multiple : 1 / 2 / cone de 3 fleches */
#define SPELL_DAMAGE_UP     4  /* Puissance : +degats des fleches */

/* --- Balance combat --- */
#define PLAYER_HEALTH 100
#define PLAYER_RADIUS 12.0f

/* Degats des ennemis au corps a corps. */
#define ENEMY_DAMAGE_SKELETON 10
#define ENEMY_DAMAGE_BAT      6
#define ENEMY_DAMAGE_MINOTAUR 18
#define ENEMY_DAMAGE_TROLL    28
#define ENEMY_ATTACK_COOLDOWN 1.0f   /* secondes entre deux attaques d'un meme ennemi */
#define ENEMY_ATTACK_RANGE    10.0f  /* distance supplementaire pour toucher le joueur */

/* Fleches : degats et cooldown de base (avant buffs). */
#define ARROW_DAMAGE_BASE    25
#define ARROW_COOLDOWN_BASE  1.2f    /* secondes entre deux tirs */

/* Buffs des sorts. */
#define ATTACK_SPEED_REDUCTION_PER_LEVEL 0.15f  /* -15% cooldown par niveau */
#define MOVE_SPEED_BONUS_PER_LEVEL     30.0f  /* +30 px/s par niveau */
#define DAMAGE_BONUS_PER_LEVEL          10     /* +10 degats par niveau */

/* Tir multiple (spell 3) : niveau 1 = 1 fleche, 2 = 2 fleches paralleles,
   3+ = cone de 3 fleches (espacement angulaire). */
#define MAX_ARROWS_PER_PLAYER 3
#define CONE_ARROW_SPREAD_DEG 20.0f  /* angle entre deux fleches du cone */

#endif
