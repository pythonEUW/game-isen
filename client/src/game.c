#include "game.h"
#include "game_config.h"
#include "levelup.h"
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

/* Une spritesheet d'animation : frames carrees de SPRITE_NATIVE px sur une
   seule ligne horizontale (direction droite ; on retourne pour la gauche). */
typedef struct {
    Texture2D sheet;
    int frames;
    float fps;
} AnimSheet;

static Texture2D load_texture_fallback(const char *path)
{
    Texture2D t = LoadTexture(path);
    if (!IsTextureValid(t))
        t = LoadTexture(TextFormat("../%s", path)); /* lance depuis build/ */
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

    Texture2D spell_texture = LoadTexture("assets/spell.png"); /* sprite de test des attaques */

    double last_stats_print = GetTime();

    /* Sprites Tiny Swords (Archer noir) : idle = 6 frames, run = 4 frames. */
    AnimSheet idle, run;
    anim_load(&idle, "assets/archer_idle.png", IDLE_FPS);
    anim_load(&run, "assets/archer_run.png", RUN_FPS);
    Texture2D tilemap = load_texture_fallback("assets/tilemap.png");
    int frame = 0;
    float frame_timer = 0.0f;
    float facing = 1.0f;

    LevelUpScreen levelup = {0};
    levelup_load(&levelup);
    /* Offre de test locale (F1 en Debug), independante du serveur. */
    bool debug_offer = false;
    uint32_t debug_spells[SPELL_CHOICES];

    while (!WindowShouldClose() && !IsKeyPressed(KEY_ESCAPE)) {
        network_client_poll(nc); /* entretient la connexion et lit les reponses */

#ifndef NDEBUG
        if (IsKeyPressed(KEY_F1) && nc->offer_count == 0 && !debug_offer) {
            levelup_roll_debug_offer(debug_spells);
            debug_offer = true;
        }
#endif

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
            for (int i = 0; i < MAX_ENEMIES; i++) {
                const EnemyStatePacket *enemy = &nc->enemies[i];
                if (!enemy->active) continue;
                Vector2 pos = {enemy->x, enemy->y};
                const char *name;
                Color color;
                Color outline;
                switch ((EnemyType)enemy->enemy_type) {
                    case ENEMY_TYPE_BAT:
                        name = "Chauve-souris";
                        color = PURPLE;
                        outline = VIOLET;
                        break;
                    case ENEMY_TYPE_MINOTAUR:
                        name = "Minotaure";
                        color = DARKBROWN;
                        outline = BROWN;
                        break;
                    case ENEMY_TYPE_SKELETON:
                    default:
                        name = "Squelette";
                        color = BEIGE;
                        outline = RAYWHITE;
                        break;
                }
                DrawCircleV(pos, ENEMY_RADIUS, color);
                DrawCircleLines((int)pos.x, (int)pos.y, ENEMY_RADIUS, outline);
                DrawText(TextFormat("%s - Nv.%u", name, enemy->level),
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
            for (int i = 0; i < MAX_XP_ORBS; i++) {
                const XpOrbStatePacket *orb = &nc->xp_orbs[i];
                if (!orb->active || orb->id == 0) continue;
                Vector2 pos = {orb->x, orb->y};
                DrawCircleV(pos, XP_ORB_RADIUS, SKYBLUE);
                DrawCircleLines((int)pos.x, (int)pos.y, XP_ORB_RADIUS, BLUE);
                DrawText(TextFormat("+%u", orb->xp), (int)pos.x - 6, (int)pos.y - 22, 10, WHITE);
            }
        } else {
            draw_anim(current, frame, facing, player, WHITE);
            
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
    if (IsTextureValid(tilemap))
        UnloadTexture(tilemap);
    levelup_unload(&levelup);
    network_client_send_input(nc, 0, 0);
    UnloadTexture(spell_texture);
}
