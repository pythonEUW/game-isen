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

static void arrow_sounds_update(ArrowTrack tracks[MAX_PLAYERS], const NetworkClient *nc)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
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
    const char *name;
    const char *path;
    int native;
    float draw;
    AnimSheet anim;
} EnemySprite;

static EnemySprite enemy_sprites[] = {
    [ENEMY_TYPE_SKELETON] = { "Squelette",      "assets/enemy_skull.png",    192, 80.0f },
    [ENEMY_TYPE_BAT]      = { "Chauve-souris",  "assets/enemy_bat.png",      192, 48.0f },
    [ENEMY_TYPE_MINOTAUR] = { "Minotaure",      "assets/enemy_minotaur.png", 320, 200.0f },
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

    Texture2D spell_texture = LoadTexture("assets/spell.png"); /* sprite de test des attaques */

    double last_stats_print = GetTime();

    /* Sprites Tiny Swords (Archer noir) : idle = 6 frames, run = 4 frames. */
    AnimSheet idle, run;
    anim_load(&idle, "assets/archer_idle.png", IDLE_FPS, SPRITE_NATIVE, SPRITE_DRAW);
    anim_load(&run, "assets/archer_run.png", RUN_FPS, SPRITE_NATIVE, SPRITE_DRAW);
    Texture2D tilemap = load_texture_fallback("assets/tilemap.png");
    int frame = 0;
    float frame_timer = 0.0f;
    float facing = 1.0f;

    /* Sprites ennemis : une sheet par type, une frame globale partagee. */
    for (int t = 0; t < ENEMY_SPRITE_COUNT; t++)
        anim_load(&enemy_sprites[t].anim, enemy_sprites[t].path, ENEMY_FPS,
                  enemy_sprites[t].native, enemy_sprites[t].draw);
    int enemy_frame = 0;
    float enemy_frame_timer = 0.0f;
    /* Facing par ennemi, deduit du deplacement horizontal observe. */
    float enemy_prev_x[MAX_ENEMIES] = {0};
    float enemy_facing[MAX_ENEMIES] = {0};
    bool enemy_seen[MAX_ENEMIES] = {false};
    for (int i = 0; i < MAX_ENEMIES; i++)
        enemy_facing[i] = 1.0f;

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
    ArrowTrack arrow_tracks[MAX_PLAYERS] = {0};
    int prev_offers = 0; /* pour jouer le son de level up a chaque nouvelle offre */

    LevelUpScreen levelup = {0};
    levelup_load(&levelup);
    /* Offre de test locale (F1 en Debug), independante du serveur. */
    bool debug_offer = false;
    uint32_t debug_spells[SPELL_CHOICES];

    while (!WindowShouldClose() && !IsKeyPressed(KEY_ESCAPE)) {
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

        /* Animation : sheet "run" quand le joueur bouge, "idle" sinon */
        const AnimSheet *current = (dx != 0.0f || dy != 0.0f) ? &run : &idle;
        if (dx < 0.0f) facing = -1.0f;
        else if (dx > 0.0f) facing = 1.0f;
        if (current->frames > 0) {
            frame_timer += GetFrameTime();
            if (frame_timer >= 1.0f / current->fps) {
                frame_timer -= 1.0f / current->fps;
                frame = (frame + 1) % current->frames;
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

        if (nc->peer != NULL) {
            for (int i = 0; i < MAX_PLAYERS; i++)
                if (nc->players[i].active && nc->players[i].id == nc->player_id)
                    player = (Vector2){nc->players[i].x, nc->players[i].y};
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
                    int idx = map_is_solid(&map, x, y) ? WALL_TILES[(x * 7 + y * 13) % 3]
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
                draw_anim(&es->anim, enemy_frame, enemy_facing[i], pos, ENEMY_RADIUS, WHITE);
                DrawText(TextFormat("%s - Nv.%u", es->name, enemy->level),
                         (int)pos.x - 45, (int)pos.y - 28, 14, WHITE);
            }
            for (int i = 0; i < MAX_PLAYERS; i++) {
                const SpellStatePacket *spell = &nc->spells[i];
                if (!spell->active || spell->id == 0) continue;
                Vector2 pos = {spell->x, spell->y};
                if (IsTextureValid(spell_texture))
                    DrawTexturePro(spell_texture,
                                   (Rectangle){0, 0, (float)spell_texture.width, (float)spell_texture.height},
                                   (Rectangle){pos.x - 12, pos.y - 12, 24, 24},
                                   (Vector2){0, 0}, 0.0f, WHITE);
                else
                    DrawCircleV(pos, 8.0f, ORANGE); /* repli si le sprite n'est pas charge */
            }
        } else {
            draw_anim(current, frame, facing, player, PLAYER_RADIUS, WHITE);

        }
        EndMode2D();
                
        DrawText(nc->peer != NULL ? TextFormat("En ligne : %d/%d joueurs", count, MAX_PLAYERS) :
                 "Hors ligne - exploration locale", 12, 34, 16, LIGHTGRAY);

        /* Re-lu apres le choix : l'offre suivante de la file s'affiche directement. */
        const InventoryPacket *inventory = nc->has_inventory ? &nc->inventory : NULL;
        if (nc->offer_count > 0)
            levelup_draw(&levelup, nc->offers[0].level, nc->offers[0].spells, inventory);
        else if (debug_offer)
            levelup_draw(&levelup, 0, debug_spells, inventory);
        EndDrawing();
    }
    anim_unload(&idle);
    anim_unload(&run);
    for (int t = 0; t < ENEMY_SPRITE_COUNT; t++)
        anim_unload(&enemy_sprites[t].anim);
    if (IsTextureValid(tilemap))
        UnloadTexture(tilemap);
    if (IsMusicValid(music))
        UnloadMusicStream(music);
    if (IsMusicValid(footsteps))
        UnloadMusicStream(footsteps);
    sound_unload();
    levelup_unload(&levelup);
    network_client_send_input(nc, 0, 0);
    UnloadTexture(spell_texture);
}
