#include "game.h"
#include "levelup.h"
#include "game_config.h"
#include "map.h"
#include "protocol.h"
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

typedef struct {
    Texture2D sheet;
    int frames;
    float fps;
} AnimSheet;

static Texture2D load_texture_fallback(const char *path)
{
    Texture2D t = LoadTexture(path);
    if (!IsTextureValid(t))
        t = LoadTexture(TextFormat("../%s", path));
    return t;
}

static void anim_load(AnimSheet *a, const char *path, float fps)
{
    a->sheet = load_texture_fallback(path);
    a->frames = IsTextureValid(a->sheet) ? a->sheet.width / SPRITE_NATIVE : 0;
    a->fps = fps;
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
static void draw_anim(const AnimSheet *a, int frame, float facing, Vector2 pos, Color tint)
{
    if (IsTextureValid(a->sheet) && a->frames > 0) {
        Rectangle src = {(float)(frame % a->frames) * SPRITE_NATIVE, 0.0f,
                         facing * SPRITE_NATIVE, (float)SPRITE_NATIVE};
        Rectangle dst = {pos.x - SPRITE_DRAW / 2.0f,
                         pos.y - SPRITE_DRAW / 2.0f,
                         SPRITE_DRAW, SPRITE_DRAW};
        DrawTexturePro(a->sheet, src, dst, (Vector2){0.0f, 0.0f}, 0.0f, tint);
    } else {
        DrawCircleV(pos, PLAYER_RADIUS, tint);
    }
}

void game_run(NetworkClient *nc)
{
    GameMap map;
    map_init(&map, MAP_DEFAULT_SEED);
    Vector2 player = {PLAYER_SPAWN_X, PLAYER_SPAWN_Y};
    Camera2D camera = {0};
    camera.zoom = 2.0f; /* > 1.0 = zoom sur le joueur (molette pour ajuster) */
    SetTargetFPS(GAME_TICK_RATE);

    LevelUpScreen levelup = {0};
    bool debug_offer = false;
    uint8_t debug_choices[UPGRADE_CHOICES];

    /* Sprites Tiny Swords (Archer noir) : idle = 6 frames, run = 4 frames. */
    AnimSheet idle, run;
    anim_load(&idle, "assets/monk_idle.png", IDLE_FPS);
    anim_load(&run, "assets/monk_run.png", RUN_FPS);
    Texture2D tilemap = load_texture_fallback("assets/tilemap.png");
    int frame = 0;
    float frame_timer = 0.0f;
    float facing = 1.0f;

    while (!WindowShouldClose() && !IsKeyPressed(KEY_ESCAPE)) {
        network_client_poll(nc); /* entretient la connexion et lit les reponses */

#ifndef NDEBUG
        if (IsKeyPressed(KEY_F1) && !nc->levelup_pending && !debug_offer) {
            upgrade_roll_choices(debug_choices);
            debug_offer = true;
        }
#endif

        float dx = 0.0f, dy = 0.0f;
        bool choosing = nc->levelup_pending || debug_offer;
        if (choosing) {
            /* Pendant le choix, le joueur ne bouge plus (input 0,0 envoye au serveur). */
            int picked = levelup_update(&levelup);
            if (picked >= 0) {
                if (debug_offer) {
                    printf("[debug] carte choisie : %s\n",
                           upgrade_name((UpgradeId)debug_choices[picked]));
                    debug_offer = false;
                } else {
                    network_client_send_upgrade_choice(nc, (uint8_t)picked);
                }
                levelup.selected = 0;
            }
        } else {
            dx = (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) -
                 (IsKeyDown(KEY_A) || IsKeyDown(KEY_Q) || IsKeyDown(KEY_LEFT));
            dy = (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) -
                 (IsKeyDown(KEY_W) || IsKeyDown(KEY_Z) || IsKeyDown(KEY_UP));
        }
        network_client_send_input(nc, (int8_t)dx, (int8_t)dy);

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
                draw_anim(current, frame, facing, pos, WHITE);
                DrawText(TextFormat("J%u%s", other->id, self ? " (toi)" : ""),
                         (int)pos.x - 18, (int)pos.y - 30, 10, WHITE);
            }
        } else {
            draw_anim(current, frame, facing, player, WHITE);
            
        }
        EndMode2D();
                
        DrawText(nc->peer != NULL ? TextFormat("En ligne : %d/%d joueurs", count, MAX_PLAYERS) :
                 "Hors ligne - exploration locale", 12, 34, 16, LIGHTGRAY);

        if (debug_offer)
            levelup_draw(&levelup, 0, debug_choices);
        else if (nc->levelup_pending)
            levelup_draw(&levelup, nc->level, nc->levelup_choices);
        EndDrawing();
    }
    anim_unload(&idle);
    anim_unload(&run);
    if (IsTextureValid(tilemap))
        UnloadTexture(tilemap);
    network_client_send_input(nc, 0, 0);
}
