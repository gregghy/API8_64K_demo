#ifndef AUDIO_HELPER_H
#define AUDIO_HELPER_H

#include <SDL.h>
#include <SDL_mixer.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  Mix_Music *music;
} AudioState;

void audioInit(AudioState *state, const char *midFile);
void audioStartPlayback(AudioState *state);
void audioQuit(AudioState *state);

#ifdef __cplusplus
}
#endif

#endif
