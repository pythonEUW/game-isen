#include "game.h"
#include "game_config.h"
#include "levelup.h"
#include "map.h"
#include "protocol.h"
#include "sound.h"
#include <math.h>
#include <stdio.h>
#include <raylib.h>

#define SPRITE_NATIVE 192 /* taille native d'une frame dans les PNG Tiny Swords */
#define SPRITE_DRAW   72  /* taille d'affichage du sprite (48 x 1.5) */
#define RUN_FPS       8   /* images par seconde de la course */
#define IDLE_FPS      4   /* images par seconde de l'inaction */
#define SHOOT_FPS     10  /* images par seconde de l'anim de tir */

#define TILE_NATIVE   16  /* taille native d'une tuile dans la tilemap */
#define TILEMAP_COLS  36  /* colonnes de tilemap.png (576/16) : grille 36 cols x 24 ligs */
#define TILE_IDX(col, lig) ((col) + (lig) * TILEMAP_COLS)
#define TILE_GROUND_A TILE_IDX(2, 1)   /* idx 0 */
#define TILE_GROUND_B TILE_IDX(2, 1)   /* idx 38 */
static const int WALL_TILES[3] = {TILE_IDX(30, 18), TILE_IDX(25, 18), TILE_IDX(34, 22)};

/* Une spritesheet d'animation : frames carrees de `native` px sur une
   seule ligne horizontale (direction droite ; on retourne pour la gauche),
   affichee en `draw` px a l'ecran. */
typedef struct {
    Texture2D sheet;
    int frames;
    float fps;
    int native;  /* taille d'une frame dans le PNG */
    float draw;  /* taille d'affichage a l'ecran */
} AnimSheet;

static Texture2D load_texture_fallback(const char *path)
{
    Texture2D t = LoadTexture(path);
    if (!IsTextureValid(t))
        t = LoadTexture(TextFormat("../%s", path)); /* lance depuis build/ */
    return t;
}

static void anim_load(AnimSheet *a, const char *path, float fps, int native, float draw)
{
    a->sheet = load_texture_fallback(path);
    a->frames = IsTextureValid(a->sheet) ? a->sheet.width / native : 0;
    a->fps = fps;
    a->native = native;
    a->draw = draw;
}

static void anim_unload(AnimSheet *a)
{
    if (IsTextureValid(a->sheet))
        UnloadTexture(a->sheet);
}

/* Dessine une tuile de la tilemap (idx = colonne + ligne * TILEMAP_COLS),
   redimensionnee a TILE_SIZE a l'ecran. */
static void draw_tile(Texture2D tm, int idx, int px, int py)
{
    Rectangle src = {(float)(idx % TILEMAP_COLS) * TILE_NATIVE,
                     (float)(idx / TILEMAP_COLS) * TILE_NATIVE,
                     TILE_NATIVE, TILE_NATIVE};
    Rectangle dst = {(float)px, (float)py, TILE_SIZE, TILE_SIZE};
    DrawTexturePro(tm, src, dst, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
}
/* Dessine les murs avec les sprites decoupes (assets/Tilemap_color1_*.png).
   Les PNG font 64 px par case de 64 : on les dessine a TILE_SIZE/2 par case.
   Segment horizontal : triple wall (3 cases x 2 de haut) par paquets de 3
   cases (un mur de 10 = 3 triple walls + 1 wall simple), residu de 1-2
   cases en wall simple, un par case. Segment vertical (mur de cote) :
   top_triple_wall (1 case x 3 de haut) par paquets de 3, residu en top_wall,
   et un vrai wall simple (moitie basse du sprite) sur la derniere case. */
static void draw_wall_sprites(const GameMap *map, Texture2D triple, Texture2D wall,
                              Texture2D top_triple, Texture2D top_wall)
{
    bool covered[MAP_HEIGHT][MAP_WIDTH] = {{false}};
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            if (covered[y][x] || !map_is_solid(map, x, y))
                continue;
            int run_h = 0;
            while (x + run_h < MAP_WIDTH && map_is_solid(map, x + run_h, y))
                run_h++;
            int run_v = 0;
            while (y + run_v < MAP_HEIGHT && map_is_solid(map, x, y + run_v))
                run_v++;
            if (run_h >= run_v) {
                /* Segment horizontal : le sprite de 2 cases de haut depasse
                   d'une case vers le haut (clamp sur la bordure nord). */
                int py = (y > 0) ? (y - 1) * TILE_SIZE : 0;
                int cx = x;
                int left = run_h;
                while (left >= 3) {
                    DrawTexturePro(triple, (Rectangle){0, 0, 192, 128},
                        (Rectangle){(float)(cx * TILE_SIZE), (float)py,
                                    3.0f * TILE_SIZE, 2.0f * TILE_SIZE},
                        (Vector2){0, 0}, 0.0f, WHITE);
                    covered[y][cx] = covered[y][cx + 1] = covered[y][cx + 2] = true;
                    cx += 3;
                    left -= 3;
                }
                while (left > 0) {
                    DrawTexturePro(wall, (Rectangle){0, 0, 64, 128},
                        (Rectangle){(float)(cx * TILE_SIZE), (float)py,
                                    (float)TILE_SIZE, 2.0f * TILE_SIZE},
                        (Vector2){0, 0}, 0.0f, WHITE);
                    covered[y][cx] = true;
                    cx++;
                    left--;
                }
            } else {
                /* Segment vertical (mur de cote) : top_triple_wall par
                   paquets de 3 cases de haut, residu en top_wall, et un vrai
                   wall simple (moitie basse) sur la derniere case. */
                int cy = y;
                int left = run_v;
                while (left >= 3) {
                    DrawTexturePro(top_triple, (Rectangle){0, 0, 64, 192},
                        (Rectangle){(float)(x * TILE_SIZE), (float)(cy * TILE_SIZE),
                                    (float)TILE_SIZE, 3.0f * TILE_SIZE},
                        (Vector2){0, 0}, 0.0f, WHITE);
                    covered[cy][x] = covered[cy + 1][x] = covered[cy + 2][x] = true;
                    cy += 3;
                    left -= 3;
                }
                while (left > 1) {
                    DrawTexturePro(top_wall, (Rectangle){0, 0, 64, 64},
                        (Rectangle){(float)(x * TILE_SIZE), (float)(cy * TILE_SIZE),
                                    (float)TILE_SIZE, (float)TILE_SIZE},
                        (Vector2){0, 0}, 0.0f, WHITE);
                    covered[cy][x] = true;
                    cy++;
                    left--;
                }
                if (left == 1) {
                    DrawTexturePro(wall, (Rectangle){0, 64, 64, 64},
                        (Rectangle){(float)(x * TILE_SIZE), (float)(cy * TILE_SIZE),
                                    (float)TILE_SIZE, (float)TILE_SIZE},
                        (Vector2){0, 0}, 0.0f, WHITE);
                    covered[cy][x] = true;
                }
            }
        }
    }
}

/* Dessine une frame centree sur le cercle de collision (pos = son centre).
   `facing` = -1 retourne le sprite horizontalement.
   Retombe sur un cercle si la texture est absente. */
static void draw_anim(const AnimSheet *a, int frame, float facing, Vector2 pos, float radius, Color tint)
{
    if (IsTextureValid(a->sheet) && a->frames > 0) {
        Rectangle src = {(float)(frame % a->frames) * a->native, 0.0f,
                         facing * a->native, (float)a->native};
        Rectangle dst = {pos.x - a->draw / 2.0f,
                         pos.y - a->draw / 2.0f,
                         a->draw, a->draw};
        DrawTexturePro(a->sheet, src, dst, (Vector2){0.0f, 0.0f}, 0.0f, tint);
    } else {
        DrawCircleV(pos, radius, tint);
    }
}

/* Sprites des ennemis (Enemy Pack Tiny Swords) : une sheet par EnemyType,
   chargee une seule fois et partagee par tous les ennemis du meme type. */
#define ENEMY_FPS 8

#define MUSIC_PATH "assets/music.ogg" /* .ogg, .mp3, .wav ou .flac */
#define MUSIC_VOLUME 0.5f

/* Bruit de pas : boucle jouee tant que le joueur se deplace, en pause sinon. */
#define FOOTSTEPS_PATH "assets/sounds/catfox_alex-running-in-wet-grass-235969.mp3"
#define FOOTSTEPS_VOLUME 0.4f

static Music load_music_fallback(const char *path)
{
    Music m = LoadMusicStream(path);
    if (!IsMusicValid(m))
        m = LoadMusicStream(TextFormat("../%s", path)); /* lance depuis build/ */
    return m;
}

/* Sons des fleches. Le serveur ne signale ni tir ni impact : il envoie a
   chaque tick l'etat de la fleche de chaque joueur (PACKET_SPELL_STATE).
   - nouvelle fleche : elle (re)apparait, ou saute d'un coup jusqu'au tireur
     (le serveur relance une fleche a chaque cooldown) ;
   - tir : la nouvelle fleche commence a avancer (si aucun ennemi n'est en vue,
     elle reste immobile et ne fait pas de bruit) ;
   - impact : une fleche en vol devient inactive avec 0 pv (ennemi touche). */
#define ARROW_RESPAWN_JUMP 24.0f /* deplacement entre 2 frames = nouvelle fleche */
#define OTHER_PLAYER_VOLUME 0.5f /* fleches des autres joueurs, moins fort */

typedef struct {
    uint32_t id;  /* joueur tireur suivi dans ce slot (0 = aucun) */
    bool active;
    float x, y;
    bool armed;   /* nouvelle fleche pas encore partie */
    bool flying;  /* fleche partie : un impact est possible */
} ArrowTrack;

static void arrow_sounds_update(ArrowTrack tracks[MAX_PLAYERS * MAX_ARROWS_PER_PLAYER], const NetworkClient *nc)
{
    for (int i = 0; i < MAX_PLAYERS * MAX_ARROWS_PER_PLAYER; i++) {
        const SpellStatePacket *s = &nc->spells[i];
        ArrowTrack *t = &tracks[i];
        /* Slot reattribue a un autre joueur : on repart de zero. Une fleche deja
           active a ce moment est consideree en vol, pour entendre son impact. */
        if (t->id != s->id)
            *t = (ArrowTrack){.id = s->id, .active = s->active, .x = s->x, .y = s->y,
                              .flying = s->active};
        if (s->id == 0)
            continue;

        float volume = s->id == nc->player_id ? 1.0f : OTHER_PLAYER_VOLUME;
        float moved = hypotf(s->x - t->x, s->y - t->y);

        if (s->active && (!t->active || moved > ARROW_RESPAWN_JUMP)) {
            t->armed = true;   /* nouvelle fleche, posee sur le tireur */
            t->flying = false; /* l'ancienne a expire sans toucher */
        } else if (s->active && t->armed && moved > 0.0f) {
            sound_play(SFX_ARROW_SHOOT, volume);
            t->armed = false;
            t->flying = true;
        } else if (!s->active && t->active && t->flying && s->health <= 0) {
            sound_play(SFX_ARROW_IMPACT, volume);
            t->flying = false;
        }

        t->active = s->active;
        t->x = s->x;
        t->y = s->y;
    }
}

typedef struct {
    const char *path;
    int native;
    float draw;
    AnimSheet anim;
    /* Animations speciales boss (Troll) : walk + attack. Inutilisees sinon. */
    AnimSheet walk;
    AnimSheet attack;
    bool is_boss;
} EnemySprite;

static EnemySprite enemy_sprites[] = {
    [ENEMY_TYPE_SKELETON] = { "assets/enemy_skull.png",    192, 80.0f,  .is_boss = false },
    [ENEMY_TYPE_BAT]      = { "assets/enemy_bat.png",      192, 48.0f,  .is_boss = false },
    [ENEMY_TYPE_MINOTAUR] = { "assets/enemy_minotaur.png", 320, 200.0f, .is_boss = false },
    [ENEMY_TYPE_TROLL]    = { "assets/enemy_troll.png",    384, 160.0f, .is_boss = true },
};
#define ENEMY_SPRITE_COUNT ((int)(sizeof enemy_sprites / sizeof enemy_sprites[0]))

void game_run(NetworkClient *nc)
{
    GameMap map;
    map_init(&map, MAP_DEFAULT_SEED);
    Vector2 player = {PLAYER_SPAWN_X, PLAYER_SPAWN_Y};
    Camera2D camera = {0};
    camera.zoom = 2.0f; /* > 1.0 = zoom sur le joueur (molette pour ajuster) */
    SetTargetFPS(GAME_TICK_RATE);

    Texture2D spell_texture = load_texture_fallback("assets/Arrow.png"); /* sprite de test des attaques */

    double last_stats_print = GetTime();

    /* Sprites Tiny Swords (Archer noir) : idle = 6 frames, run = 4, shoot = 8. */
    AnimSheet idle, run, shoot;
    anim_load(&idle, "assets/archer_idle.png", IDLE_FPS, SPRITE_NATIVE, SPRITE_DRAW);
    anim_load(&run, "assets/archer_run.png", RUN_FPS, SPRITE_NATIVE, SPRITE_DRAW);
    anim_load(&shoot, "assets/archer_shoot.png", SHOOT_FPS, SPRITE_NATIVE, SPRITE_DRAW);
    bool shoot_playing = false; /* anim de tir en cours pour le joueur local */
    Texture2D tilemap = load_texture_fallback("assets/tilemap.png");
    Texture2D wall_texture = load_texture_fallback("assets/Tilemap_color1_Wall.png");
    Texture2D triple_wall_texture = load_texture_fallback("assets/Tilemap_color1_TripleWall.png");
    Texture2D top_wall_texture = load_texture_fallback("assets/Tilemap_color1_top_wall.png");
    Texture2D top_triple_wall_texture = load_texture_fallback("assets/Tilemap_color1_top_triple_wall.png");
    bool wall_sprites_ok = IsTextureValid(wall_texture) &&
                           IsTextureValid(triple_wall_texture) &&
                           IsTextureValid(top_wall_texture) &&
                           IsTextureValid(top_triple_wall_texture);
    int frame = 0;
    float frame_timer = 0.0f;
    float facing = 1.0f;

    /* Sprites ennemis : une sheet par type, une frame globale partagee. */
    for (int t = 0; t < ENEMY_SPRITE_COUNT; t++)
        anim_load(&enemy_sprites[t].anim, enemy_sprites[t].path, ENEMY_FPS,
                  enemy_sprites[t].native, enemy_sprites[t].draw);
    /* Boss Troll : animations walk et attack en plus de l'idle. */
    anim_load(&enemy_sprites[ENEMY_TYPE_TROLL].walk, "assets/enemy_troll_walk.png",
              ENEMY_FPS, 384, 160.0f);
    anim_load(&enemy_sprites[ENEMY_TYPE_TROLL].attack, "assets/enemy_troll_attack.png",
              6.0f, 384, 160.0f);
    int enemy_frame = 0;
    float enemy_frame_timer = 0.0f;
    /* Facing par ennemi, deduit du deplacement horizontal observe. */
    float enemy_prev_x[MAX_ENEMIES] = {0};
    float enemy_facing[MAX_ENEMIES] = {0};
    bool enemy_seen[MAX_ENEMIES] = {false};
    for (int i = 0; i < MAX_ENEMIES; i++)
        enemy_facing[i] = 1.0f;

    /* Direction des fleches : angle deduit du deplacement entre deux paquets. */
    float spell_prev_x[MAX_PLAYERS * MAX_ARROWS_PER_PLAYER] = {0};
    float spell_prev_y[MAX_PLAYERS * MAX_ARROWS_PER_PLAYER] = {0};
    float spell_angle[MAX_PLAYERS * MAX_ARROWS_PER_PLAYER] = {0};
    bool spell_seen[MAX_PLAYERS * MAX_ARROWS_PER_PLAYER] = {false};

    /* Musique de fond en boucle ; si le fichier est absent, on joue sans. */
    Music music = load_music_fallback(MUSIC_PATH);
    bool music_muted = false;
    if (IsMusicValid(music)) {
        music.looping = true;
        SetMusicVolume(music, MUSIC_VOLUME);
        PlayMusicStream(music);
    }

    /* Bruit de pas : charge en streaming (fichier de plusieurs secondes),
       demarre au premier deplacement. Absent = pas de son, le jeu continue. */
    Music footsteps = load_music_fallback(FOOTSTEPS_PATH);
    bool footsteps_started = false;
    if (IsMusicValid(footsteps)) {
        footsteps.looping = true;
        SetMusicVolume(footsteps, FOOTSTEPS_VOLUME);
    }

    sound_load();
    ArrowTrack arrow_tracks[MAX_PLAYERS * MAX_ARROWS_PER_PLAYER] = {0};
    int prev_offers = 0; /* pour jouer le son de level up a chaque nouvelle offre */

    LevelUpScreen levelup = {0};
    levelup_load(&levelup);
    /* Offre de test locale (F1 en Debug), independante du serveur. */
    bool debug_offer = false;
    uint32_t debug_spells[SPELL_CHOICES];
    bool dead = false;          /* le joueur local est mort : retour au menu */
    double death_time = 0.0;    /* moment de la mort pour l'ecran de game over */

    while (!WindowShouldClose() && !IsKeyPressed(KEY_ESCAPE) &&
           !(dead && GetTime() - death_time >= 2.5)) {
        network_client_poll(nc); /* entretient la connexion et lit les reponses */

        /* Le streaming audio se met a jour a chaque frame, M = mute (musique + pas). */
        if (IsKeyPressed(KEY_M)) {
            music_muted = !music_muted;
            if (IsMusicValid(music))
                SetMusicVolume(music, music_muted ? 0.0f : MUSIC_VOLUME);
            if (IsMusicValid(footsteps))
                SetMusicVolume(footsteps, music_muted ? 0.0f : FOOTSTEPS_VOLUME);
            sound_set_muted(music_muted);
        }
        if (IsMusicValid(music))
            UpdateMusicStream(music);
        if (IsMusicValid(footsteps))
            UpdateMusicStream(footsteps);

#ifndef NDEBUG
        if (IsKeyPressed(KEY_F1) && nc->offer_count == 0 && !debug_offer) {
            levelup_roll_debug_offer(debug_spells);
            debug_offer = true;
        }
#endif

        /* Son de level up : une nouvelle offre de cartes vient d'arriver. */
        int offers = nc->offer_count + (debug_offer ? 1 : 0);
        if (offers > prev_offers)
            sound_play(SFX_LEVEL_UP, 1.0f);
        prev_offers = offers;

        arrow_sounds_update(arrow_tracks, nc);

        if (nc->peer != NULL && GetTime() - last_stats_print >= 2.0) {
            last_stats_print = GetTime();
            for (int i = 0; i < MAX_PLAYERS; i++)
                if (nc->players[i].active && nc->players[i].id == nc->player_id) {
                    printf("Joueur %u | Niveau %d | XP %d\n",
                           nc->player_id, nc->players[i].level, nc->players[i].xp);
                    break;
                }
        }
        
        /* Choix de sort non bloquant : on continue a lire le deplacement.
           L'offre affichee est celle du serveur (file nc->offers), sinon celle de test. */
        const LevelUpOffer *offer = nc->offer_count > 0 ? &nc->offers[0] : NULL;
        const uint32_t *shown_spells = offer != NULL ? offer->spells
                                     : debug_offer   ? debug_spells : NULL;
        if (shown_spells != NULL) {
            int picked = levelup_update(&levelup, shown_spells);
            if (picked >= 0) {
                uint32_t spell_id = shown_spells[picked];
                printf("Sort choisi : %s\n", levelup_spell_name(spell_id));
                sound_play(SFX_CARD_PICK, 1.0f);
                levelup_on_pick(&levelup, spell_id);
                if (offer != NULL)
                    network_client_send_spell_choice(nc, spell_id);
                else
                    debug_offer = false;
            }
        }
        float dx = (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) -
                   (IsKeyDown(KEY_A) || IsKeyDown(KEY_Q) || IsKeyDown(KEY_LEFT));
        float dy = (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) -
                   (IsKeyDown(KEY_W) || IsKeyDown(KEY_Z) || IsKeyDown(KEY_UP));
        network_client_send_input(nc, (int8_t)dx, (int8_t)dy);

        /* Bruit de pas : reprend la ou il s'etait arrete, pour eviter de
           rejouer toujours le meme debut a chaque petit deplacement. */
        bool moving = dx != 0.0f || dy != 0.0f;
        if (IsMusicValid(footsteps)) {
            bool playing = IsMusicStreamPlaying(footsteps);
            if (moving && !playing) {
                if (footsteps_started) ResumeMusicStream(footsteps);
                else { PlayMusicStream(footsteps); footsteps_started = true; }
            } else if (!moving && playing) {
                PauseMusicStream(footsteps);
            }
        }

        /* Anim de tir : en ligne tant que le serveur dit que notre sort est
           actif, hors ligne un cycle complet sur ESPACE / clic gauche. */
        if (nc->peer != NULL) {
            shoot_playing = false;
            for (int i = 0; i < MAX_PLAYERS * MAX_ARROWS_PER_PLAYER; i++)
                if (nc->spells[i].active && nc->spells[i].id == nc->player_id)
                    shoot_playing = true;
        } else if (IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            shoot_playing = true;
            frame = 0;
        }

        /* Animation : sheet "shoot" en tir, "run" quand le joueur bouge, "idle" sinon */
        const AnimSheet *current = shoot_playing ? &shoot
                                  : (dx != 0.0f || dy != 0.0f) ? &run : &idle;
        if (dx < 0.0f) facing = -1.0f;
        else if (dx > 0.0f) facing = 1.0f;
        if (current->frames > 0) {
            frame_timer += GetFrameTime();
            if (frame_timer >= 1.0f / current->fps) {
                frame_timer -= 1.0f / current->fps;
                frame = (frame + 1) % current->frames;
                /* hors ligne : on s'arrete apres un cycle de l'anim de tir */
                if (shoot_playing && nc->peer == NULL && current == &shoot && frame == 0)
                    shoot_playing = false;
            }
        }

        /* Animation globale des ennemis (tous synchronises sur la meme frame). */
        enemy_frame_timer += GetFrameTime();
        if (enemy_frame_timer >= 1.0f / ENEMY_FPS) {
            enemy_frame_timer -= 1.0f / ENEMY_FPS;
            enemy_frame++;
        }

        /* Facing des ennemis : si l'ennemi s'est deplace vers la gauche entre
           deux paquets, on retourne son sprite (comme le joueur avec dx). */
        for (int i = 0; i < MAX_ENEMIES; i++) {
            const EnemyStatePacket *enemy = &nc->enemies[i];
            if (!enemy->active) {
                enemy_seen[i] = false;
                continue;
            }
            if (!enemy_seen[i]) {
                enemy_prev_x[i] = enemy->x;
                enemy_seen[i] = true;
            } else {
                float mvx = enemy->x - enemy_prev_x[i];
                if (mvx < 0.0f) enemy_facing[i] = -1.0f;
                else if (mvx > 0.0f) enemy_facing[i] = 1.0f;
                enemy_prev_x[i] = enemy->x;
            }
        }

        /* Direction des fleches : angle atan2(dy, dx) du deplacement observe. */
        for (int i = 0; i < MAX_PLAYERS * MAX_ARROWS_PER_PLAYER; i++) {
            const SpellStatePacket *spell = &nc->spells[i];
            if (!spell->active || spell->id == 0) {
                spell_seen[i] = false;
                continue;
            }
            if (!spell_seen[i]) {
                spell_prev_x[i] = spell->x;
                spell_prev_y[i] = spell->y;
                spell_seen[i] = true;
            } else {
                float mvx = spell->x - spell_prev_x[i];
                float mvy = spell->y - spell_prev_y[i];
                if (mvx != 0.0f || mvy != 0.0f)
                    spell_angle[i] = atan2f(mvy, mvx) * 180.0f / PI;
                spell_prev_x[i] = spell->x;
                spell_prev_y[i] = spell->y;
            }
        }

        if (nc->peer != NULL) {
            for (int i = 0; i < MAX_PLAYERS; i++)
                if (nc->players[i].active && nc->players[i].id == nc->player_id) {
                    player = (Vector2){nc->players[i].x, nc->players[i].y};
                    /* Mort detectee : hp a 0 -> ecran de game over puis retour menu. */
                    if (nc->players[i].health <= 0 && !dead) {
                        dead = true;
                        death_time = GetTime();
                        printf("Joueur %u est mort.\n", nc->player_id);
                    }
                }
        } else {
            float length = sqrtf(dx * dx + dy * dy);
            if (length > 1.0f) { dx /= length; dy /= length; }
            float dt = fminf(GetFrameTime(), 0.1f);
            map_move_circle(&map, &player.x, &player.y,
                            dx * PLAYER_SPEED * dt, dy * PLAYER_SPEED * dt, PLAYER_RADIUS);
        }
        camera.offset = (Vector2){GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f};
        camera.zoom = fmaxf(1.0f, fminf(4.0f, camera.zoom + GetMouseWheelMove() * 0.25f));
        /* la zone visible a l'ecran fait offset/zoom en monde : on bloque la
           camera sur les bords de la map en tenant compte du zoom */
        float half_w = camera.offset.x / camera.zoom;
        float half_h = camera.offset.y / camera.zoom;
        camera.target.x = fmaxf(half_w,
            fminf(player.x, MAP_WIDTH * TILE_SIZE - half_w));
        camera.target.y = fmaxf(half_h,
            fminf(player.y, MAP_HEIGHT * TILE_SIZE - half_h));

        BeginDrawing();
        ClearBackground(BLACK);
        
        BeginMode2D(camera);
        for (int y = 0; y < MAP_HEIGHT; y++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                if (IsTextureValid(tilemap)) {
                    int idx = (!wall_sprites_ok && map_is_solid(&map, x, y))
                                ? WALL_TILES[(x * 7 + y * 13) % 3]
                                : ((x + y) % 2 ? TILE_GROUND_B : TILE_GROUND_A);
                    draw_tile(tilemap, idx, x * TILE_SIZE, y * TILE_SIZE);
                } else {
                    Color color = map_is_solid(&map, x, y) ?
                        (Color){70, 78, 89, 255} :
                        ((x + y) % 2 ? (Color){40, 64, 44, 255} :
                                       (Color){44, 69, 48, 255});
                    DrawRectangle(x * TILE_SIZE, y * TILE_SIZE, TILE_SIZE, TILE_SIZE, color);
                }
            }
        }
        if (wall_sprites_ok)
            draw_wall_sprites(&map, triple_wall_texture, wall_texture,
                              top_triple_wall_texture, top_wall_texture);
        int count = 0;
        if (nc->peer != NULL) {
            for (int i = 0; i < MAX_PLAYERS; i++) {
                const PlayerStatePacket *other = &nc->players[i];
                if (!other->active) continue;
                count++;
                bool self = other->id == nc->player_id;
                Vector2 pos = {other->x, other->y};
                draw_anim(current, frame, facing, pos, PLAYER_RADIUS, WHITE);
                DrawText(TextFormat("J%u%s", other->id, self ? " (toi)" : ""),
                         (int)pos.x - 18, (int)pos.y - 30, 10, WHITE);
            }
            for (int i = 0; i < MAX_ENEMIES; i++) {
                const EnemyStatePacket *enemy = &nc->enemies[i];
                if (!enemy->active) continue;
                Vector2 pos = {enemy->x, enemy->y};
                int type = enemy->enemy_type;
                if (type < 0 || type >= ENEMY_SPRITE_COUNT)
                    type = ENEMY_TYPE_SKELETON;
                const EnemySprite *es = &enemy_sprites[type];
                /* Boss Troll : anim attack s'il est proche du joueur local, walk sinon. */
                const AnimSheet *anim = &es->anim;
                if (es->is_boss) {
                    float dxp = pos.x - player.x;
                    float dyp = pos.y - player.y;
                    bool close = dxp * dxp + dyp * dyp < 80.0f * 80.0f;
                    anim = close ? &es->attack : &es->walk;
                }
                draw_anim(anim, enemy_frame, enemy_facing[i], pos, ENEMY_RADIUS, WHITE);
                /* Barre de vie au-dessus de l'ennemi. */
                int max_hp = (type == ENEMY_TYPE_BAT) ? 40 :
                             (type == ENEMY_TYPE_MINOTAUR) ? 180 :
                             (type == ENEMY_TYPE_TROLL) ? 500 : 100;
                float bar_w = (type == ENEMY_TYPE_TROLL) ? 64.0f : 32.0f;
                float ratio = enemy->health > 0 ? (float)enemy->health / max_hp : 0.0f;
                if (ratio > 1.0f) ratio = 1.0f;
                int bx = (int)pos.x - (int)(bar_w / 2);
                int by = (int)pos.y - (es->is_boss ? 90 : 32);
                DrawRectangle(bx, by, (int)bar_w, type == ENEMY_TYPE_TROLL ? 6 : 4, (Color){40, 40, 40, 255});
                DrawRectangle(bx, by, (int)(bar_w * ratio), type == ENEMY_TYPE_TROLL ? 6 : 4,
                              ratio > 0.5f ? GREEN : (ratio > 0.25f ? YELLOW : RED));
                DrawText(TextFormat("%d/%d", enemy->health, max_hp), bx + 2, by - 10, 8, WHITE);
                if (type == ENEMY_TYPE_TROLL)
                    DrawText("BOSS", bx + (int)(bar_w / 2) - 14, by - 20, 10, RED);
            }
            for (int i = 0; i < MAX_PLAYERS * MAX_ARROWS_PER_PLAYER; i++) {
                const SpellStatePacket *spell = &nc->spells[i];
                if (!spell->active || spell->id == 0) continue;
                Vector2 pos = {spell->x, spell->y};
                /* Rotation autour du centre de la fleche pour suivre sa direction. */
                DrawTexturePro(spell_texture,
                               (Rectangle){0, 0, (float)spell_texture.width, (float)spell_texture.height},
                               (Rectangle){pos.x - 12, pos.y - 12, 24, 24},
                               (Vector2){12, 12}, spell_angle[i], WHITE);
            }
            for (int i = 0; i < MAX_XP_ORBS; i++) {
                XpOrbStatePacket *orb = &nc->xp_orbs[i];
                if (!orb->active || orb->id == 0) continue;
                /* Ramassage local immediat : si le joueur local est assez proche,
                   on marque l'orbe inactif pour qu'il disparaisse tout de suite
                   (le serveur confirmera au prochain tick). */
                if (orb->active) {
                    float ox = orb->x - player.x;
                    float oy = orb->y - player.y;
                    if (ox * ox + oy * oy <= XP_ORB_PICKUP_RADIUS * XP_ORB_PICKUP_RADIUS)
                        orb->active = false;
                }
                if (!orb->active) continue;
                Vector2 pos = {orb->x, orb->y};
                DrawCircleV(pos, XP_ORB_RADIUS, SKYBLUE);
                DrawCircleLines((int)pos.x, (int)pos.y, XP_ORB_RADIUS, BLUE);
                DrawText(TextFormat("+%u", orb->xp), (int)pos.x - 6, (int)pos.y - 22, 10, WHITE);
            }
        } else {
            draw_anim(current, frame, facing, player, PLAYER_RADIUS, WHITE);
        }
        EndMode2D();
                
        DrawText(nc->peer != NULL ? TextFormat("En ligne : %d/%d joueurs", count, MAX_PLAYERS) :
                 "Hors ligne - exploration locale", 12, 34, 16, LIGHTGRAY);

        /* Barres de vie et d'XP du joueur local (coin haut gauche). */
        if (nc->peer != NULL) {
            int hp = 0, level = 1, xp = 0;
            for (int i = 0; i < MAX_PLAYERS; i++)
                if (nc->players[i].active && nc->players[i].id == nc->player_id) {
                    hp = nc->players[i].health;
                    level = nc->players[i].level;
                    xp = nc->players[i].xp;
                }
            /* Barre de vie */
            float hp_ratio = hp > 0 ? (float)hp / PLAYER_HEALTH : 0.0f;
            DrawRectangle(12, 56, 100, 10, (Color){40, 40, 40, 255});
            DrawRectangle(12, 56, (int)(100 * hp_ratio), 10,
                          hp_ratio > 0.5f ? GREEN : (hp_ratio > 0.25f ? YELLOW : RED));
            DrawText(TextFormat("PV: %d/%d", hp, PLAYER_HEALTH), 14, 54, 10, WHITE);

            /* Barre d'XP : meme formule que le serveur (100 * (level-1)^2). */
            long long xp_base = 100LL * (level - 1) * (level - 1);
            long long xp_next = 100LL * level * level;
            long long xp_into_level = xp - xp_base;
            long long xp_needed = xp_next - xp_base;
            float xp_ratio = xp_needed > 0 ? (float)xp_into_level / (float)xp_needed : 0.0f;
            if (xp_ratio > 1.0f) xp_ratio = 1.0f;
            if (xp_ratio < 0.0f) xp_ratio = 0.0f;
            DrawRectangle(12, 70, 100, 6, (Color){40, 40, 40, 255});
            DrawRectangle(12, 70, (int)(100 * xp_ratio), 6, SKYBLUE);
            DrawText(TextFormat("Niv.%d  XP: %d/%d", level, (int)xp_into_level, (int)xp_needed),
                     14, 78, 10, WHITE);
        }

        /* Re-lu apres le choix : l'offre suivante de la file s'affiche directement. */
        const InventoryPacket *inventory = nc->has_inventory ? &nc->inventory : NULL;
        if (nc->offer_count > 0)
            levelup_draw(&levelup, nc->offers[0].level, nc->offers[0].spells, inventory);
        else if (debug_offer)
            levelup_draw(&levelup, 0, debug_spells, inventory);

        /* Ecran de mort : voile rouge + texte, retour au menu apres 2.5s. */
        if (dead) {
            DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), (Color){80, 0, 0, 180});
            const char *msg = "TU ES MORT";
            DrawText(msg, GetScreenWidth()/2 - MeasureText(msg, 40)/2,
                     GetScreenHeight()/2 - 30, 40, WHITE);
            const char *sub = "Retour au menu...";
            DrawText(sub, GetScreenWidth()/2 - MeasureText(sub, 16)/2,
                     GetScreenHeight()/2 + 20, 16, LIGHTGRAY);
        }
        EndDrawing();
    }
    anim_unload(&idle);
    anim_unload(&run);
    anim_unload(&shoot);
    for (int t = 0; t < ENEMY_SPRITE_COUNT; t++) {
        anim_unload(&enemy_sprites[t].anim);
        if (enemy_sprites[t].is_boss) {
            anim_unload(&enemy_sprites[t].walk);
            anim_unload(&enemy_sprites[t].attack);
        }
    }
    if (IsTextureValid(tilemap))
        UnloadTexture(tilemap);
    if (IsTextureValid(wall_texture))
        UnloadTexture(wall_texture);
    if (IsTextureValid(triple_wall_texture))
        UnloadTexture(triple_wall_texture);
    if (IsTextureValid(top_wall_texture))
        UnloadTexture(top_wall_texture);
    if (IsTextureValid(top_triple_wall_texture))
        UnloadTexture(top_triple_wall_texture);
    if (IsMusicValid(music))
        UnloadMusicStream(music);
    if (IsMusicValid(footsteps))
        UnloadMusicStream(footsteps);
    sound_unload();
    levelup_unload(&levelup);
    network_client_send_input(nc, 0, 0);
    UnloadTexture(spell_texture);
}
