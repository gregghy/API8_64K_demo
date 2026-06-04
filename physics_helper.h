#ifndef PHYSICS_HELPER_H
#define PHYSICS_HELPER_H

#define PI 3.14159265359f
#define MAX_RIPPLES 12
#define LAKE_SCALE 80.0f
#define SPHERE_R 0.85f
#define N_BODIES 3

/* ---- Timeline ---- */
#define T_FALL_BEGIN 6.0f
#define T_FALL_END 18.0f
#define T_ANIMATED 38.0f
#define T_PEAK 62.0f
#define T_SPIRAL 90.0f
#define T_EXPLODE 121.0f
#define T_OUTRO 150.0f

/* ---- Physics tuning ---- */
#define GRAV_BASE 6.5f
#define SOFTENING2 0.2025f
#define WATER_REST 0.95f
#define CONTAINER_R 7.0f
#define MAX_SPEED 32.0f
#define WINDUP_SECS 2.0f
#define COLLISION_E 0.85f

/* ---- Energy stage parameters ---- */
#define GAIN_ANIM_LO 1.0f
#define GAIN_ANIM_HI 2.8f
#define GAIN_PEAK_HI 5.5f
#define VBOOST_ANIM 0.04f
#define VBOOST_PEAK 0.080f
#define KICK_ANIM 1.5f
#define KICK_PEAK 1.8f

/* ---- Gold solo phase ---- */
#define GOLD_DELAY 3.0f
#define GOLD_GRAV 4.2f
#define GOLD_RESTITUTION 0.82f
#define GOLD_VFLOOR 0.60f

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  float pos[3], vel[3], mass;
} Body;

typedef struct {
  float ripples[MAX_RIPPLES][4];
  int rippleWrite;
  Body bodies[N_BODIES];
  int bodiesInit;
  float lastBounceT[N_BODIES];
  float radii[N_BODIES];

  int spiralSnapTaken;
  float spiralSnap[N_BODIES][3];
  float spiralSnapVel[N_BODIES][3];

  int soloInit;
  float soloY, soloVY;

  int kickedAnimated, kickedPeak;
} PhysicsState;

void physicsInit(PhysicsState *state);
void physicsComputeSpheres(PhysicsState *state, float t, float te, float dt, float sph[N_BODIES][3]);
void physicsComputeCamera(float te, const float mid[3], float cam[3], float tgt[3]);
void physicsEmitRipple(PhysicsState *state, float x, float z, float t, float strength);
void physicsPackRipples(PhysicsState *state, float t, float out[MAX_RIPPLES * 4]);

#ifdef __cplusplus
}
#endif

#endif
