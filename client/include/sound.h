#ifndef SOUND_H
#define SOUND_H

#include <stdbool.h>

/* Effets sonores courts (fichiers dans assets/sounds/), charges en memoire.
 * La musique et les pas, plus longs, restent des Music en streaming (game.c). */
typedef enum {
    SFX_LEVEL_UP,
    SFX_CARD_PICK,
    SFX_ARROW_SHOOT,
    SFX_ARROW_IMPACT,
    SFX_COUNT
} SoundEffect;

/* A appeler apres InitAudioDevice(). Un fichier absent = effet muet. */
void sound_load(void);
void sound_unload(void);

/* Joue un effet. volume : 0..1, multiplie le volume propre a l'effet.
 * Plusieurs lectures du meme effet peuvent se superposer (fleches). */
void sound_play(SoundEffect sfx, float volume);

/* Coupe ou remet tous les effets (touche M). */
void sound_set_muted(bool muted);

#endif
