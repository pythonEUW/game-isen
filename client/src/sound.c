#include "sound.h"

#include <raylib.h>

/* Nombre de lectures simultanees possibles d'un meme effet : 4 joueurs
 * peuvent tirer en meme temps sans que les sons se coupent. */
#define SFX_VOICES 4

typedef struct {
    const char *path;   /* relatif a la racine du projet */
    float volume;       /* volume propre a l'effet, 0..1 */
    float pitch_jitter; /* variation aleatoire de hauteur (+/-), evite la repetition */
} SoundInfo;

static const SoundInfo SOUNDS[SFX_COUNT] = {
    [SFX_LEVEL_UP]     = {"assets/sounds/levelUP.mp3",      0.7f, 0.0f},
    [SFX_CARD_PICK]    = {"assets/sounds/pick_card.mp3",    0.7f, 0.0f},
    [SFX_ARROW_SHOOT]  = {"assets/sounds/arrow_shoot.mp3",  0.5f, 0.08f},
    [SFX_ARROW_IMPACT] = {"assets/sounds/arrow_impact.mp3", 0.6f, 0.08f},
};

static Sound voices[SFX_COUNT][SFX_VOICES]; /* [0] = son charge, [1..] = alias */
static int next_voice[SFX_COUNT];
static bool muted;

/* Meme logique que les textures et la musique : lance depuis la racine du
 * projet ou depuis build/. */
static Sound load_sound_fallback(const char *path)
{
    if (FileExists(path))
        return LoadSound(path);
    const char *parent = TextFormat("../%s", path);
    if (FileExists(parent))
        return LoadSound(parent);
    TraceLog(LOG_WARNING, "SOUND: fichier introuvable : %s", path);
    return (Sound){0};
}

void sound_load(void)
{
    for (int s = 0; s < SFX_COUNT; s++) {
        voices[s][0] = load_sound_fallback(SOUNDS[s].path);
        for (int v = 1; v < SFX_VOICES; v++)
            voices[s][v] = IsSoundValid(voices[s][0]) ? LoadSoundAlias(voices[s][0]) : (Sound){0};
        next_voice[s] = 0;
    }
}

void sound_unload(void)
{
    for (int s = 0; s < SFX_COUNT; s++) {
        /* Les alias d'abord : ils partagent les donnees du son principal. */
        for (int v = 1; v < SFX_VOICES; v++)
            if (IsSoundValid(voices[s][v])) UnloadSoundAlias(voices[s][v]);
        if (IsSoundValid(voices[s][0])) UnloadSound(voices[s][0]);
        for (int v = 0; v < SFX_VOICES; v++)
            voices[s][v] = (Sound){0};
    }
}

void sound_play(SoundEffect sfx, float volume)
{
    if (muted || sfx < 0 || sfx >= SFX_COUNT)
        return;

    /* Tourne sur les voix : la plus ancienne est reutilisee si toutes jouent. */
    Sound snd = voices[sfx][next_voice[sfx]];
    next_voice[sfx] = (next_voice[sfx] + 1) % SFX_VOICES;
    if (!IsSoundValid(snd))
        return;

    float jitter = SOUNDS[sfx].pitch_jitter;
    float pitch = 1.0f + jitter * (GetRandomValue(-100, 100) / 100.0f);
    SetSoundVolume(snd, SOUNDS[sfx].volume * volume);
    SetSoundPitch(snd, pitch);
    PlaySound(snd);
}

void sound_set_muted(bool m)
{
    muted = m;
    if (!muted)
        return;
    for (int s = 0; s < SFX_COUNT; s++)
        for (int v = 0; v < SFX_VOICES; v++)
            if (IsSoundValid(voices[s][v])) StopSound(voices[s][v]);
}
