#include <GL4D/gl4dg.h>
#include <GL4D/gl4du.h>
#include <GL4D/gl4duw_SDL2.h>
#include <stdlib.h>

#include "audio_helper.h"
#include "physics_helper.h"
#include "text_helper.h"

static int _ww = 1920, _wh = 1080;
static GLuint _rayPId, _textPId;
static GLuint _quadId;
static double _startTime = 0.0;

static AudioState _audioState;
static TextState _textState;
static PhysicsState _physicsState;

static void init(void);
static void draw(void);
static void resize(int w, int h);
static void quit(void);

// text animation: a fade in, b fully visible, c fade out, d invisible
static float fadeBand(float t, float a, float b, float c, float d) {
  if (t < a || t > d)
    return 0;
  if (t < b)
    return (t - a) / (b - a);
  if (t < c)
    return 1;
  return 1 - (t - c) / (d - c);
}

static void renderRayPass(float t, const float cam[3], const float tgt[3],
                          const float sph[N_BODIES][3], const float ripples[]) {
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, _ww, _wh);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glDisable(GL_DEPTH_TEST);

  glUseProgram(_rayPId);
  glUniform2f(glGetUniformLocation(_rayPId, "dim"), (float)_ww, (float)_wh);
  glUniform1f(glGetUniformLocation(_rayPId, "time"), t);
  glUniform3f(glGetUniformLocation(_rayPId, "cameraPos"), cam[0], cam[1], cam[2]);
  glUniform3f(glGetUniformLocation(_rayPId, "camTarget"), tgt[0], tgt[1], tgt[2]);
  static const float MOON_X = 0.0f, MOON_Y = 70.0f, MOON_Z = -180.0f;
  static const float MOON_R = 18.0f;
  glUniform3f(glGetUniformLocation(_rayPId, "moonPos"), MOON_X, MOON_Y, MOON_Z);
  glUniform1f(glGetUniformLocation(_rayPId, "moonRadius"), MOON_R);

  static const float COLORS[N_BODIES][3] = {
      {1.00f, 0.78f, 0.34f},
      {0.95f, 0.96f, 0.98f},
      {0.96f, 0.46f, 0.36f},
  };

  float spherePos[N_BODIES * 3];
  float sphereRadii[N_BODIES];
  float sphereColors[N_BODIES * 3];
  for (int i = 0; i < N_BODIES; ++i) {
    // you want [x1, y1, z1, x2, y2, z2, ...]
    spherePos[i * 3 + 0] = sph[i][0];
    spherePos[i * 3 + 1] = sph[i][1];
    spherePos[i * 3 + 2] = sph[i][2];
    sphereRadii[i] = _physicsState.radii[i];
    sphereColors[i * 3 + 0] = COLORS[i][0];
    sphereColors[i * 3 + 1] = COLORS[i][1];
    sphereColors[i * 3 + 2] = COLORS[i][2];
  }
  glUniform3fv(glGetUniformLocation(_rayPId, "spherePos"), N_BODIES, spherePos);
  glUniform1fv(glGetUniformLocation(_rayPId, "sphereRadii"), N_BODIES, sphereRadii);
  glUniform3fv(glGetUniformLocation(_rayPId, "sphereColors"), N_BODIES, sphereColors);
  glUniform4fv(glGetUniformLocation(_rayPId, "ripples"), MAX_RIPPLES, ripples);
  gl4dgDraw(_quadId);
}

static void renderTextPass(float te) {
  glUseProgram(_textPId);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  float introA = fadeBand(te, 0.3f, 2.0f, 4.5f, 6.0f);
  if (introA > 0.0f) {
    textDrawQuad(_textState.title, 0.5f, 0.76f, 0.28f, introA, _ww, _wh, _textPId, _quadId);
    textDrawQuad(_textState.subtitle, 0.5f, 0.33f, 0.06f, introA, _ww, _wh, _textPId, _quadId);
    textDrawQuad(_textState.author, 0.5f, 0.25f, 0.05f, introA * 0.9f, _ww, _wh, _textPId, _quadId);
    textDrawQuad(_textState.footer, 0.5f, 0.08f, 0.04f, introA * 0.75f, _ww, _wh, _textPId, _quadId);
  }

  if (te >= T_OUTRO) {
    float ot = te - T_OUTRO;
    float outA = fadeBand(ot, 0.3f, 2.0f, 13.0f, 16.0f);
    if (outA > 0.0f) {
      textDrawQuad(_textState.title, 0.5f, 0.78f, 0.22f, outA, _ww, _wh, _textPId, _quadId);
      textDrawQuadTinted(_textState.end, 0.5f, 0.52f, 0.07f, outA, 0.05f, 0.05f, 0.06f, _ww, _wh, _textPId, _quadId);
      textDrawQuad(_textState.demoBy, 0.5f, 0.28f, 0.045f, outA * 0.9f, _ww, _wh, _textPId, _quadId);
      textDrawQuad(_textState.musicCred, 0.5f, 0.08f, 0.032f, outA * 0.7f, _ww, _wh, _textPId, _quadId);
    }
    if (ot > 16.0f)
      exit(EXIT_SUCCESS);
  }

  glDisable(GL_BLEND);
  glEnable(GL_DEPTH_TEST);
  glUseProgram(0);
}

static void init(void) {
  _rayPId = gl4duCreateProgram("<vs>shaders/raytrace.vs", "<fs>shaders/raytrace.fs", NULL);
  _textPId = gl4duCreateProgram("<vs>shaders/text.vs", "<fs>shaders/text.fs", NULL);
  _quadId = gl4dgGenQuadf();
  glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
  glEnable(GL_DEPTH_TEST);
  gl4duGenMatrix(GL_FLOAT, "projectionMatrix");
  gl4duGenMatrix(GL_FLOAT, "modelMatrix");
  gl4duGenMatrix(GL_FLOAT, "viewMatrix");
  physicsInit(&_physicsState);
  audioInit(&_audioState, "32CD.mid");
  textInit(&_textState);
  resize(_ww, _wh);
  _startTime = gl4dGetElapsedTime() / 1000.0;
}

static void draw(void) {
  float t = (float)(gl4dGetElapsedTime() * 0.001);
  float te = (float)(gl4dGetElapsedTime() / 1000.0 - _startTime);
  static float lastT = -1.0f;
  float dt = lastT < 0.0f ? 1.0f / 60.0f : (t - lastT);
  if (dt <= 0.0f || dt > 0.25f)
    dt = 1.0f / 60.0f;
  lastT = t;

  float sph[N_BODIES][3];

  static int _musicStarted = 0;
  if (!_musicStarted && te >= T_FALL_BEGIN) {
    audioStartPlayback(&_audioState);
    _musicStarted = 1;
  }

  physicsComputeSpheres(&_physicsState, t, te, dt, sph);
  // camera to the middle of the spheres
  float pairMid[3] = {0, 0, 0};
  {
    int vis = 0;
    for (int i = 0; i < N_BODIES; ++i) {
      if (_physicsState.radii[i] > 0.01f) {
        pairMid[0] += sph[i][0];
        pairMid[1] += sph[i][1];
        pairMid[2] += sph[i][2];
        vis++;
      }
    }
    if (vis > 0) {
      pairMid[0] /= (float)vis;
      pairMid[1] /= (float)vis;
      pairMid[2] /= (float)vis;
    }
  }
  float cam[3], tgt[3];
  physicsComputeCamera(te, pairMid, cam, tgt);
  float ripples[MAX_RIPPLES * 4];
  physicsPackRipples(&_physicsState, t, ripples);
  renderRayPass(t, cam, tgt, sph, ripples);
  renderTextPass(te);
}

static void resize(int w, int h) {
  _ww = w;
  _wh = h;
  GLfloat aspect = (GLfloat)_ww / (GLfloat)_wh;
  gl4duBindMatrix("projectionMatrix");
  gl4duLoadIdentityf();
  gl4duFrustumf(-aspect, aspect, -1.0f, 1.0f, 2.0f, 260.0f);
  glViewport(0, 0, _ww, _wh);
}

static void quit(void) {
  audioQuit(&_audioState);
  textQuit(&_textState);
  gl4duClean(GL4DU_ALL);
}

int main(int argc, char **argv) {
  if (!gl4duwCreateWindow(argc, argv, "鏡花水月", 20, 20, _ww, _wh, GL4DW_RESIZABLE | GL4DW_SHOWN)) return 1;
  init();
  atexit(quit);
  gl4duwResizeFunc(resize);
  gl4duwDisplayFunc(draw);
  gl4duwMainLoop();
  return 0;
}
