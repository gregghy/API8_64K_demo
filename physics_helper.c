#include "physics_helper.h"
#include <math.h>

// smooth movements
static float clampf(float x, float a, float b) {
  return x < a ? a : (x > b ? b : x);
}
static float smooth01(float x) {
  x = clampf(x, 0, 1);
  return x * x * (3 - 2 * x);
}
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

static const float MOON_X = 0.0f, MOON_Y = 70.0f, MOON_Z = -180.0f;

#define ORBIT_CX 0.0f
#define ORBIT_CY 5.0f
#define ORBIT_CZ -3.0f

// init spheres
static const float BODY_MASS[N_BODIES] = {1.4f, 1.0f, 1.2f};
static const float BODY_INIT_POS[N_BODIES][3] = {
    {ORBIT_CX - 2.6f, ORBIT_CY + 1.6f, ORBIT_CZ - 0.6f},
    {ORBIT_CX + 2.4f, ORBIT_CY + 0.8f, ORBIT_CZ + 0.8f},
    {ORBIT_CX + 0.2f, ORBIT_CY + 3.0f, ORBIT_CZ - 1.4f},
};
static const float BODY_INIT_VEL[N_BODIES][3] = {
  {0.80f, 3.20f, 3.40f},
  {-1.10f, -2.40f, -2.80f},
  {0.40f, -0.80f, -0.60f},
};

// hide spheres
static void introPos(int i, float out[3]) {
  float a = (float)i * (2.0f * PI / (float)N_BODIES);
  out[0] = MOON_X + 0.55f * cosf(a);
  out[1] = MOON_Y + 0.35f * sinf(a);
  out[2] = MOON_Z + 2.0f;
}

void physicsInit(PhysicsState *state) {
  if (!state) return;
  for (int i = 0; i < MAX_RIPPLES; ++i) {
    state->ripples[i][0] = state->ripples[i][1] = state->ripples[i][2] = -1.0f;
    state->ripples[i][3] = 0.0f;
  }
  state->rippleWrite = 0;
  state->bodiesInit = 0;
  state->spiralSnapTaken = 0;
  for (int i = 0; i < N_BODIES; ++i)
    for (int k = 0; k < 3; ++k) {
      state->spiralSnap[i][k] = 0.0f;
      state->spiralSnapVel[i][k] = 0.0f;
    }
  state->soloInit = 0;
  state->soloY = 0.0f;
  state->soloVY = 0.0f;
  state->kickedAnimated = 0;
  state->kickedPeak = 0;
  for (int i = 0; i < N_BODIES; ++i) {
    state->lastBounceT[i] = -1000.0f;
    state->radii[i] = (i == 2) ? 0.0f : SPHERE_R;
    for (int k = 0; k < 3; ++k) {
      state->bodies[i].pos[k] = 0.0f;
      state->bodies[i].vel[k] = 0.0f;
    }
    state->bodies[i].mass = BODY_MASS[i];
  }
}

// ripples ring buffer for X, Y, time and strenght of all the ripples

// record ripple
void physicsEmitRipple(PhysicsState *state, float x, float z, float t, float strength) {
  int k = state->rippleWrite;
  state->ripples[k][0] = x / LAKE_SCALE + 0.5f;
  state->ripples[k][1] = z / LAKE_SCALE + 0.5f;
  state->ripples[k][2] = t;
  state->ripples[k][3] = strength;
  state->rippleWrite = (state->rippleWrite + 1) % MAX_RIPPLES;
}

// pack ripples for OpenGL
void physicsPackRipples(PhysicsState *state, float t, float out[MAX_RIPPLES * 4]) {
  for (int i = 0; i < MAX_RIPPLES; ++i) {
    float age = state->ripples[i][2] >= 0.0f ? (t - state->ripples[i][2]) : 999.0f;
    int alive = age >= 0.0f && age < 5.0f;
    out[i * 4 + 0] = alive ? state->ripples[i][0] : -1.0f;
    out[i * 4 + 1] = alive ? state->ripples[i][1] : -1.0f;
    out[i * 4 + 2] = alive ? state->ripples[i][2] : -1.0f;
    out[i * 4 + 3] = alive ? state->ripples[i][3] : 0.0f;
  }
}

void physicsComputeCamera(float te, const float mid[3], float cam[3], float tgt[3]) {
  const float MOON_CAM[3] = {0.0f, 30.0f, -50.0f};
  const float MOON_TGT[3] = {MOON_X, MOON_Y, MOON_Z};
  const float WATER_CAM[3] = {0.0f, 6.0f, 16.0f};
  const float WATER_TGT_BASE[3] = {0.0f, 4.0f, -8.0f};

  float dCam[3], dTgt[3];

  if (te < T_FALL_BEGIN) {
    for (int i = 0; i < 3; ++i) {
      dCam[i] = MOON_CAM[i];
      dTgt[i] = MOON_TGT[i];
    }
  } else if (te < T_FALL_END) {
    float u = smooth01((te - T_FALL_BEGIN) / (T_FALL_END - T_FALL_BEGIN));
    float tTgt[3] = {mid[0], WATER_TGT_BASE[1] + 0.1f * mid[1], WATER_TGT_BASE[2] + mid[2] * 0.1f};
    for (int i = 0; i < 3; ++i) {
      dCam[i] = lerpf(MOON_CAM[i], WATER_CAM[i], u);
      dTgt[i] = lerpf(MOON_TGT[i], tTgt[i], u);
    }
  } else if (te >= T_OUTRO) {
    float u = smooth01((te - T_OUTRO) / 4.0f);
    for (int i = 0; i < 3; ++i) {
      dCam[i] = lerpf(WATER_CAM[i], MOON_CAM[i], u);
      dTgt[i] = lerpf(WATER_TGT_BASE[i], MOON_TGT[i], u);
    }
  } else {
    // target not static, follow spheres
    dCam[0] = WATER_CAM[0];
    dCam[1] = WATER_CAM[1] + 0.2f;
    dCam[2] = WATER_CAM[2];
    dTgt[0] = mid[0] * 0.5f;
    dTgt[1] = WATER_TGT_BASE[1] + mid[1] * 0.25f;
    dTgt[2] = WATER_TGT_BASE[2] + mid[2] * 0.25f;
  }

  // stabilize camera
  static float sCam[3] = {0.0f, 30.0f, -50.0f};
  static float sTgt[3] = {0.0f, 70.0f, -180.0f};
  static float prevTe = -1.0f;

  if (prevTe < 0.0f) {
    for (int i = 0; i < 3; ++i) {
      sCam[i] = dCam[i];
      sTgt[i] = dTgt[i];
    }
  } else {
    float dt = te - prevTe;
    if (dt < 0.0f || dt > 0.25f) dt = 1.0f / 60.0f;
    float rate = 8.0f;
    float alpha = 1.0f - expf(-rate * dt);
    for (int i = 0; i < 3; ++i) {
      sCam[i] += (dCam[i] - sCam[i]) * alpha;
      sTgt[i] += (dTgt[i] - sTgt[i]) * alpha;
    }
  }
  prevTe = te;

  for (int i = 0; i < 3; ++i) {
    cam[i] = sCam[i];
    tgt[i] = sTgt[i];
  }
}

static void physicsStepNBody(PhysicsState *state, float dt, float te, float gain, float windEnv) {
  const float baseY = SPHERE_R;
  const float G = GRAV_BASE * gain;

  // fluid simulation
  int steps = (int)ceilf(dt / 0.005f);
  if (steps < 1) steps = 1;
  if (steps > 16) steps = 16;
  float h = dt / (float)steps;

  for (int step = 0; step < steps; ++step) {
    // gravity pull
    float acc[N_BODIES][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
    for (int i = 0; i < N_BODIES; ++i) {
      for (int j = i + 1; j < N_BODIES; ++j) {
        float dx = state->bodies[j].pos[0] - state->bodies[i].pos[0];
        float dy = state->bodies[j].pos[1] - state->bodies[i].pos[1];
        float dz = state->bodies[j].pos[2] - state->bodies[i].pos[2];

        // Plummer Softening if they get close
        float r2 = dx * dx + dy * dy + dz * dz + SOFTENING2;
        float invR3 = 1.0f / (r2 * sqrtf(r2));

        float fi = G * state->bodies[j].mass * invR3;
        float fj = G * state->bodies[i].mass * invR3;
        acc[i][0] += fi * dx;
        acc[i][1] += fi * dy;
        acc[i][2] += fi * dz;
        acc[j][0] -= fj * dx;
        acc[j][1] -= fj * dy;
        acc[j][2] -= fj * dz;
      }
    }
    // smooth acceleration
    if (windEnv > 0.0f) {
      for (int i = 0; i < N_BODIES; ++i)
        for (int k = 0; k < 3; ++k)
          acc[i][k] += BODY_INIT_VEL[i][k] * windEnv;
    }
    for (int i = 0; i < N_BODIES; ++i) {
      float rx = state->bodies[i].pos[0] - ORBIT_CX;
      float ry = state->bodies[i].pos[1] - ORBIT_CY;
      float rz = state->bodies[i].pos[2] - ORBIT_CZ;
      float r = sqrtf(rx * rx + ry * ry + rz * rz);

      // prevent spheres going too far with spring
      if (r > CONTAINER_R && r > 1e-4f) {
        float over = r - CONTAINER_R;
        float kk = 6.0f * over + 2.5f * over * over;
        acc[i][0] -= kk * rx / r;
        acc[i][1] -= kk * ry / r;
        acc[i][2] -= kk * rz / r;
      }
    }

    // Euler integration
    for (int i = 0; i < N_BODIES; ++i) {
      for (int k = 0; k < 3; ++k)
        state->bodies[i].vel[k] += acc[i][k] * h;
      float vx = state->bodies[i].vel[0];
      float vy = state->bodies[i].vel[1];
      float vz = state->bodies[i].vel[2];
      float sp = sqrtf(vx * vx + vy * vy + vz * vz);
      if (sp > MAX_SPEED) {
        float s = MAX_SPEED / sp;
        state->bodies[i].vel[0] *= s;
        state->bodies[i].vel[1] *= s;
        state->bodies[i].vel[2] *= s;
      }
      for (int k = 0; k < 3; ++k)
        state->bodies[i].pos[k] += state->bodies[i].vel[k] * h;
    }
    { // Spheres collisions
      float dx = state->bodies[1].pos[0] - state->bodies[0].pos[0];
      float dy = state->bodies[1].pos[1] - state->bodies[0].pos[1];
      float dz = state->bodies[1].pos[2] - state->bodies[0].pos[2];
      float r2 = dx * dx + dy * dy + dz * dz;
      float minR = 2.0f * SPHERE_R;
      if (r2 < minR * minR && r2 > 1e-6f) {
        float r = sqrtf(r2);
        float nx = dx / r, ny = dy / r, nz = dz / r;
        float overlap = minR - r;
        float m0 = state->bodies[0].mass, m1 = state->bodies[1].mass;
        float invSum = 1.0f / (m0 + m1);
        state->bodies[0].pos[0] -= nx * overlap * (m1 * invSum);
        state->bodies[0].pos[1] -= ny * overlap * (m1 * invSum);
        state->bodies[0].pos[2] -= nz * overlap * (m1 * invSum);
        state->bodies[1].pos[0] += nx * overlap * (m0 * invSum);
        state->bodies[1].pos[1] += ny * overlap * (m0 * invSum);
        state->bodies[1].pos[2] += nz * overlap * (m0 * invSum);
        float vrx = state->bodies[1].vel[0] - state->bodies[0].vel[0];
        float vry = state->bodies[1].vel[1] - state->bodies[0].vel[1];
        float vrz = state->bodies[1].vel[2] - state->bodies[0].vel[2];
        float vn = vrx * nx + vry * ny + vrz * nz;
        if (vn < 0.0f) {
          float jimp = -(1.0f + COLLISION_E) * vn * (m0 * m1) * invSum;
          float jx = jimp * nx, jy = jimp * ny, jz = jimp * nz;
          state->bodies[0].vel[0] -= jx / m0;
          state->bodies[0].vel[1] -= jy / m0;
          state->bodies[0].vel[2] -= jz / m0;
          state->bodies[1].vel[0] += jx / m1;
          state->bodies[1].vel[1] += jy / m1;
          state->bodies[1].vel[2] += jz / m1;
        }
      }
    }
    // Water collision
    float tNow = te + h * (float)(step + 1);
    for (int i = 0; i < N_BODIES; ++i) {
      if (state->bodies[i].pos[1] < baseY && state->bodies[i].vel[1] < 0.0f) {
        state->bodies[i].pos[1] = baseY;
        float vyIn = state->bodies[i].vel[1];
        state->bodies[i].vel[1] = -vyIn * WATER_REST;
        if (i != 2 && -vyIn > 0.4f && (tNow - state->lastBounceT[i]) > 0.15f) {
          float impactStr = clampf(-vyIn * 0.16f, 0.12f, 0.70f);
          physicsEmitRipple(state, state->bodies[i].pos[0], state->bodies[i].pos[2], tNow, impactStr);
          state->lastBounceT[i] = tNow;
        }
      }
      if (state->bodies[i].pos[1] < baseY) state->bodies[i].pos[1] = baseY;
    }
  }
}

void physicsComputeSpheres(PhysicsState *state, float t, float te, float dt, float sph[N_BODIES][3]) {
  (void) t;
  const float baseY = SPHERE_R;

  // spheres in the moon
  if (te < T_FALL_BEGIN) {
    for (int i = 0; i < N_BODIES; ++i)
      introPos(i, sph[i]);
    return;
  }

  // get spheres down smoothly
  if (te < T_FALL_END) {
    float u = smooth01((te - T_FALL_BEGIN) / (T_FALL_END - T_FALL_BEGIN));
    float drop = u * u;
    for (int i = 0; i < N_BODIES; ++i) {
      float start[3];
      introPos(i, start);
      sph[i][0] = lerpf(start[0], BODY_INIT_POS[i][0], u);
      sph[i][1] = lerpf(start[1], BODY_INIT_POS[i][1], drop);
      sph[i][2] = lerpf(start[2], BODY_INIT_POS[i][2], u);
    }
    return;
  }

  if (!state->bodiesInit) {
    for (int i = 0; i < N_BODIES; ++i) {
      for (int k = 0; k < 3; ++k) {
        state->bodies[i].pos[k] = BODY_INIT_POS[i][k];
        state->bodies[i].vel[k] = 0.0f;
      }
      state->bodies[i].mass = BODY_MASS[i];
    }
    state->bodiesInit = 1;
  }

  static const float TGT[3] = {0.0f, 10.0f, -3.0f};
  static const float REST_POS[N_BODIES][3] = {
      {TGT[0] + SPHERE_R, TGT[1], TGT[2]},
      {TGT[0] - SPHERE_R, TGT[1], TGT[2]},
      {TGT[0], TGT[1], TGT[2]},
  };

  // silver disappears
  if (te >= T_EXPLODE) {
    state->radii[2] = 0.0f;
    sph[2][0] = REST_POS[2][0];
    sph[2][1] = REST_POS[2][1];
    sph[2][2] = REST_POS[2][2];

    float ts = te - T_EXPLODE;
    const float gAcc = 9.8f;

    sph[1][0] = REST_POS[1][0];
    sph[1][2] = REST_POS[1][2];
    float silverFallY = REST_POS[1][1] - 0.5f * gAcc * ts * ts;
    const float sinkDuration = 1.2f;
    if (silverFallY > baseY) {
      sph[1][1] = silverFallY;
      state->radii[1] = SPHERE_R;
    } else {
      if (state->lastBounceT[1] < T_EXPLODE) {
        physicsEmitRipple(state, REST_POS[1][0], REST_POS[1][2], te, 1.0f);
        state->lastBounceT[1] = 1e9f;
      }
      float impactT = sqrtf(2.0f * (REST_POS[1][1] - baseY) / gAcc);
      float u = (ts - impactT) / sinkDuration;
      if (u < 1.0f) {
        sph[1][1] = baseY - u * SPHERE_R * 1.2f;
        state->radii[1] = SPHERE_R * (1.0f - smooth01(u));
      } else {
        sph[1][0] = 0.0f;
        sph[1][1] = -1000.0f;
        sph[1][2] = 0.0f;
        state->radii[1] = 0.0f;
      }
    }

    float goldTs = ts - GOLD_DELAY;

    // gold waits and then drops
    if (goldTs <= 0.0f) {
      sph[0][0] = REST_POS[0][0];
      sph[0][1] = REST_POS[0][1];
      sph[0][2] = REST_POS[0][2];
      state->radii[0] = SPHERE_R;
      state->soloInit = 0;
    } else {
      if (!state->soloInit) {
        state->soloY = REST_POS[0][1];
        state->soloVY = 0.0f;
        state->soloInit = 1;
      }

      if (state->soloVY != 0.0f || state->soloY > baseY) {
        state->soloVY -= GOLD_GRAV * dt;
        state->soloY += state->soloVY * dt;
        if (state->soloY < baseY && state->soloVY < 0.0f) {
          state->soloY = baseY;
          state->soloVY = -state->soloVY * GOLD_RESTITUTION;
          if (state->soloVY < GOLD_VFLOOR)
            state->soloVY = 0.0f;
          if ((te - state->lastBounceT[0]) > 0.10f) {
            float impactStr =
                clampf(state->soloVY * 0.12f + 0.35f, 0.25f, 0.80f);
            physicsEmitRipple(state, REST_POS[0][0], REST_POS[0][2], te,
                              impactStr);
            state->lastBounceT[0] = te;
          }
        }
      }
      sph[0][0] = REST_POS[0][0];
      sph[0][1] = state->soloY;
      sph[0][2] = REST_POS[0][2];
      state->radii[0] = SPHERE_R;
    }
    return;
  }

  // spiral dance to the peak
  if (te >= T_SPIRAL) {
    if (!state->spiralSnapTaken) {
      for (int i = 0; i < N_BODIES; ++i) {
        for (int k = 0; k < 3; ++k) {
          state->spiralSnap[i][k] = state->bodies[i].pos[k];
          state->spiralSnapVel[i][k] = state->bodies[i].vel[k];
        }
        if (i != 2 && state->spiralSnapVel[i][1] < 0.0f) {
          state->spiralSnapVel[i][1] = 0.0f;
        }
      }
      state->spiralSnapTaken = 1;
    }
    float u = (te - T_SPIRAL) / (T_EXPLODE - T_SPIRAL);
    if (u < 0.0f) u = 0.0f;
    if (u > 1.0f) u = 1.0f;
    float us = smooth01(u);
    float snap = us * us * us * us;

    float ds = te - T_SPIRAL;
    float driftFade = 1.0f - smooth01(ds / 2.0f);
    float u2 = smooth01(fminf(1.0f, u * 1.5f));
    for (int k = 0; k < 3; ++k) {
      float drift = state->spiralSnap[2][k] + state->spiralSnapVel[2][k] * ds;
      float park = lerpf(state->spiralSnap[2][k], REST_POS[2][k], u2);
      sph[2][k] = lerpf(park, drift, driftFade);
    }
    state->radii[2] = 0.0f;

    const float turns = 5.0f;
    for (int i = 0; i < 2; ++i) {
      float dx0 = state->spiralSnap[i][0] - TGT[0];
      float dz0 = state->spiralSnap[i][2] - TGT[2];
      float r0 = sqrtf(dx0 * dx0 + dz0 * dz0);
      if (r0 < 1e-3f) r0 = 1.0f;
      float theta0 = atan2f(dz0, dx0);
      float dirSign = (i == 0) ? 1.0f : -1.0f;
      float theta = theta0 + dirSign * us * turns * 2.0f * PI;
      float r = lerpf(r0, SPHERE_R * 1.05f, us * us);
      float x = TGT[0] + r * cosf(theta);
      float z = TGT[2] + r * sinf(theta);
      float y = lerpf(state->spiralSnap[i][1], TGT[1], us);
      float spiralBlend[3];
      spiralBlend[0] = lerpf(x, REST_POS[i][0], snap);
      spiralBlend[1] = lerpf(y, REST_POS[i][1], snap);
      spiralBlend[2] = lerpf(z, REST_POS[i][2], snap);
      for (int k = 0; k < 3; ++k) {
        float drift = state->spiralSnap[i][k] + state->spiralSnapVel[i][k] * ds;
        sph[i][k] = lerpf(spiralBlend[k], drift, driftFade);
      }
      if (sph[i][1] < baseY) sph[i][1] = baseY;
      state->radii[i] = SPHERE_R;
    }
    return;
  }

  // smooth music transition movements
  const float WINDUP = WINDUP_SECS;
  float windPhase = (te - T_FALL_END) / WINDUP;
  float windEnv = 0.0f;
  if (windPhase >= 0.0f && windPhase <= 1.0f) {
    windEnv = 6.0f * windPhase * (1.0f - windPhase) / WINDUP;
  }

  float gain = 1.0f;
  float vBoostPerSec = 0.0f;
  if (te >= T_PEAK) {
    float pu = (te - T_PEAK) / (T_SPIRAL - T_PEAK);
    if (pu > 1.0f) pu = 1.0f;
    gain = lerpf(GAIN_ANIM_HI, GAIN_PEAK_HI, smooth01(pu));
    vBoostPerSec = VBOOST_PEAK;
    if (!state->kickedPeak) {
      for (int i = 0; i < N_BODIES; ++i)
        for (int k = 0; k < 3; ++k)
          state->bodies[i].vel[k] *= KICK_PEAK;
      state->kickedPeak = 1;
    }
  } else if (te >= T_ANIMATED) {
    float pu = (te - T_ANIMATED) / (T_PEAK - T_ANIMATED);
    if (pu > 1.0f) pu = 1.0f;
    gain = lerpf(GAIN_ANIM_LO, GAIN_ANIM_HI, smooth01(pu));
    vBoostPerSec = VBOOST_ANIM;
    if (!state->kickedAnimated) {
      for (int i = 0; i < N_BODIES; ++i)
        for (int k = 0; k < 3; ++k)
          state->bodies[i].vel[k] *= KICK_ANIM;
      state->kickedAnimated = 1;
    }
  }
  if (vBoostPerSec > 0.0f) {
    float vBoost = 1.0f + vBoostPerSec * dt;
    for (int i = 0; i < N_BODIES; ++i)
      for (int k = 0; k < 3; ++k)
        state->bodies[i].vel[k] *= vBoost;
  }

  physicsStepNBody(state, dt, te, gain, windEnv);

  for (int i = 0; i < N_BODIES; ++i) {
    sph[i][0] = state->bodies[i].pos[0];
    sph[i][1] = state->bodies[i].pos[1];
    sph[i][2] = state->bodies[i].pos[2];
  }
}
