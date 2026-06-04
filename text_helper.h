#ifndef TEXT_HELPER_H
#define TEXT_HELPER_H

#include <SDL.h>
#include <SDL_ttf.h>
#include <GL4D/gl4dg.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  GLuint tex;
  int w, h;
} TextTex;

typedef struct {
  TextTex title;
  TextTex subtitle;
  TextTex author;
  TextTex footer;

  TextTex end;
  TextTex demoBy;
  TextTex musicCred;
} TextState;

void textInit(TextState *state);
void textQuit(TextState *state);
void textDeleteTex(TextTex *t);
void textDrawQuad(TextTex t, float cx, float cy, float scale, float alpha, int ww, int wh, GLuint programId, GLuint quadId);
void textDrawQuadTinted(TextTex t, float cx, float cy, float scale, float alpha, float tr, float tg, float tb, int ww, int wh, GLuint programId, GLuint quadId);

#ifdef __cplusplus
}
#endif

#endif
