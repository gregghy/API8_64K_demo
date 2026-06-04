#include "audio_helper.h"
#include <stdio.h>

static int fileReadable(const char *path) {
  SDL_RWops *rw = SDL_RWFromFile(path, "rb");
  if (!rw) return 0;
  SDL_RWclose(rw);
  return 1;
}

static void configureDefaultSoundFont(void) {
  const char *envSf = SDL_getenv("SDL_SOUNDFONTS");
  if (envSf && envSf[0] && fileReadable(envSf)) return;
  static const char *candidates[] = {
      "/usr/share/soundfonts/FluidR3_GM.sf2",
      "/usr/share/soundfonts/default.sf2",
      "/usr/share/soundfonts/freepats-general-midi.sf2",
      "/usr/share/sounds/sf2/FluidR3_GM.sf2",
      "/usr/share/sounds/sf2/default-GM.sf2",
      "/usr/share/sounds/sf2/TimGM6mb.sf2",
      "/usr/share/sounds/sf3/default-GM.sf3",
  };
  for (size_t i = 0; i < sizeof(candidates) / sizeof(*candidates); ++i) {
    if (fileReadable(candidates[i])) {
      SDL_setenv("SDL_SOUNDFONTS", candidates[i], 0);
      return;
    }
  }
  fprintf(stderr, "No usable soundfont found in default locations.\n");
}

void audioInit(AudioState *state, const char *midFile) {
  if (!state) return;
  state->music = NULL;
  if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) return;
  configureDefaultSoundFont();
  Mix_Init(MIX_INIT_MID);
  if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) < 0) {
    fprintf(stderr, "Mix_OpenAudio failed: %s\n", Mix_GetError());
    return;
  }
  state->music = Mix_LoadMUS(midFile);
  if (!state->music) {
    fprintf(stderr, "Mix_LoadMUS failed: %s\n", Mix_GetError());
    return;
  }
  Mix_VolumeMusic(MIX_MAX_VOLUME);
}

void audioStartPlayback(AudioState *state) {
  if (!state || !state->music) return;
  Mix_PlayMusic(state->music, 0);
}

void audioQuit(AudioState *state) {
  if (!state) return;
  if (state->music) {
    Mix_HaltMusic();
    Mix_FreeMusic(state->music);
    state->music = NULL;
  }
  Mix_CloseAudio();
  Mix_Quit();
}
