#include "text_helper.h"

static TextTex loadTextTex(const char *path, int pt, const char *text,
                           SDL_Color c) {
  TextTex t = {0, 0, 0};
  TTF_Font *font = TTF_OpenFont(path, pt);
  if (!font) return t;
  SDL_Surface *s = TTF_RenderUTF8_Blended_Wrapped(font, text, c, 2048);
  TTF_CloseFont(font);
  if (!s) return t;
  SDL_Surface *rgba = SDL_CreateRGBSurface(0, s->w, s->h, 32, 0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000);
  SDL_BlitSurface(s, NULL, rgba, NULL);

  glGenTextures(1, &t.tex);
  glBindTexture(GL_TEXTURE_2D, t.tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgba->w, rgba->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba->pixels);
  t.w = rgba->w;
  t.h = rgba->h;
  SDL_FreeSurface(rgba);
  SDL_FreeSurface(s);
  return t;
}

static const char *findFont(const char *const *candidates, int count) {
  for (int i = 0; i < count; ++i) {
    TTF_Font *f = TTF_OpenFont(candidates[i], 12);
    if (f) {
      TTF_CloseFont(f);
      return candidates[i];
    }
  }
  return NULL;
}

void textInit(TextState *state) {
  if (!state) return;
  state->title.tex = 0;
  state->subtitle.tex = 0;
  state->author.tex = 0;
  state->footer.tex = 0;

  state->end.tex = 0;
  state->demoBy.tex = 0;
  state->musicCred.tex = 0;
  if (TTF_Init() != 0) return;

  static const char *cjkCandidates[] = {
      "/usr/share/fonts/noto-cjk/NotoSerifCJK-Regular.ttc",
      "/usr/share/fonts/opentype/noto/NotoSerifCJK-Regular.ttc",
      "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/google-noto-cjk/NotoSerifCJK-Regular.ttc",
      "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/OTF/NotoSerifCJK-Regular.ttc",
      "/usr/share/fonts/OTF/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/truetype/noto/NotoSerifCJK-Regular.ttc",
      "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
      "/usr/share/fonts/noto-cjk/NotoSerifCJKjp-Regular.otf",
      "/usr/share/fonts/noto-cjk/NotoSansCJKjp-Regular.otf",
  };

  static const char *latinCandidates[] = {
      "/usr/share/fonts/noto/NotoSerif-Regular.ttf",
      "/usr/share/fonts/truetype/noto/NotoSerif-Regular.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
      "/usr/share/fonts/dejavu/DejaVuSerif.ttf",
      "/usr/share/fonts/truetype/liberation/LiberationSerif-Regular.ttf",
      "/usr/share/fonts/liberation-serif/LiberationSerif-Regular.ttf",
      "/usr/share/fonts/truetype/freefont/FreeSerif.ttf",
  };
  const int nCjk = (int)(sizeof(cjkCandidates) / sizeof(*cjkCandidates));
  const int nLatin = (int)(sizeof(latinCandidates) / sizeof(*latinCandidates));

  const char *cjkFont = findFont(cjkCandidates, nCjk);
  const char *latinFont = findFont(latinCandidates, nLatin);
  const char *textFont = cjkFont ? cjkFont : latinFont;

  SDL_Color white = {245, 240, 220, 255};
  SDL_Color soft = {220, 215, 200, 255};

  state->title = loadTextTex(cjkFont, 220, "鏡花水月", white);
  state->subtitle = loadTextTex(
      textFont, 56, "\"Flower in the mirror, moon in the water\"", soft);
  state->author = loadTextTex(textFont, 44, "Gregorio Silvestri", soft);
  state->footer = loadTextTex(textFont, 36, "API8 64K demo track", soft);

  state->end = loadTextTex(textFont, 72, "The End", white);
  state->demoBy = loadTextTex(textFont, 40, "Demo by Gregorio Silvestri", soft);
  state->musicCred = loadTextTex(textFont, 28, "Music: \"32 Cogwork Dancers\" by Criminal is licensed under a Creative Commons License.", soft);
}

void textDeleteTex(TextTex *t) {
  if (t->tex) {
    glDeleteTextures(1, &t->tex);
    t->tex = 0;
  }
}

void textQuit(TextState *state) {
  if (!state) return;
  textDeleteTex(&state->title);
  textDeleteTex(&state->subtitle);
  textDeleteTex(&state->author);
  textDeleteTex(&state->footer);

  textDeleteTex(&state->end);
  textDeleteTex(&state->demoBy);
  textDeleteTex(&state->musicCred);
  TTF_Quit();
}

void textDrawQuadTinted(TextTex t, float cx, float cy, float scale, float alpha,
                        float tr, float tg, float tb, int ww, int wh,
                        GLuint programId, GLuint quadId) {
  if (!t.tex) return;
  float h = scale;
  float w = scale * ((float)t.w / (float)t.h) * ((float)wh / (float)ww);
  glUniform4f(glGetUniformLocation(programId, "rect"), cx - w * 0.5f, cy - h * 0.5f, w, h);
  glUniform1f(glGetUniformLocation(programId, "alpha"), alpha);
  glUniform3f(glGetUniformLocation(programId, "tint"), tr, tg, tb);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, t.tex);
  glUniform1i(glGetUniformLocation(programId, "tex"), 0);
  gl4dgDraw(quadId);
}

void textDrawQuad(TextTex t, float cx, float cy, float scale, float alpha, int ww, int wh, GLuint programId, GLuint quadId) {
  textDrawQuadTinted(t, cx, cy, scale, alpha, 1.0f, 1.0f, 1.0f, ww, wh, programId, quadId);
}
