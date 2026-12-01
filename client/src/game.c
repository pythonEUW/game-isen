#include "game.h"
#include "game_config.h"
#include "levelup.h"
#include "map.h"
#include "protocol.h"
#include <math.h>
#include <stdio.h>
#include <raylib.h>

void game_run(NetworkClient *nc)
{
    GameMap map;
    map_init(&map, MAP_DEFAULT_SEED);
    Vector2 player = {PLAYER_SPAWN_X, PLAYER_SPAWN_Y};
    Camera2D camera = {0};
    camera.zoom = 1.0f;
    SetTargetFPS(GAME_TICK_RATE);

    double last_stats_print = GetTime();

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
        camera.target.x = fmaxf(camera.offset.x,
            fminf(player.x, MAP_WIDTH * TILE_SIZE - camera.offset.x));
        camera.target.y = fmaxf(camera.offset.y,
            fminf(player.y, MAP_HEIGHT * TILE_SIZE - camera.offset.y));

        BeginDrawing();
        ClearBackground(BLACK);
        
        BeginMode2D(camera);
        for (int y = 0; y < MAP_HEIGHT; y++) {
            for (int x = 0; x < MAP_WIDTH; x++) {
                Color color = map_is_solid(&map, x, y) ?
                    (Color){70, 78, 89, 255} :
                    ((x + y) % 2 ? (Color){40, 64, 44, 255} :
                                   (Color){44, 69, 48, 255});
                DrawRectangle(x * TILE_SIZE, y * TILE_SIZE, TILE_SIZE, TILE_SIZE, color);
            }
        }
        int count = 0;
        if (nc->peer != NULL) {
            const Color colors[MAX_PLAYERS] = {SKYBLUE, ORANGE, LIME, VIOLET};
            for (int i = 0; i < MAX_PLAYERS; i++) {
                const PlayerStatePacket *other = &nc->players[i];
                if (!other->active) continue;
                count++;
                bool self = other->id == nc->player_id;
                Vector2 pos = {other->x, other->y};
                DrawCircleV(pos, PLAYER_RADIUS, colors[(other->id - 1) % MAX_PLAYERS]);
                DrawCircleLines((int)pos.x, (int)pos.y, PLAYER_RADIUS, self ? WHITE : DARKGRAY);
                DrawText(TextFormat("J%u%s", other->id, self ? " (toi)" : ""),
                         (int)pos.x - 18, (int)pos.y - 30, 16, WHITE);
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
        } else {
            DrawCircleV(player, PLAYER_RADIUS, SKYBLUE);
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
    levelup_unload(&levelup);
    network_client_send_input(nc, 0, 0);
}
