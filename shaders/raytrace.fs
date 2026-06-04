#version 330
in vec2 vsoTexCoord;
out vec4 fragColor;

uniform vec2 dim;
uniform float time;
uniform vec3 cameraPos;
uniform vec3 camTarget;
uniform vec3 moonPos;
uniform float moonRadius;
uniform vec3 spherePos[3];
uniform float sphereRadii[3];
uniform vec3 sphereColors[3];
uniform vec4 ripples[12];

const float PI        = 3.14159265359;
const float RAY_EPS   = 1e-3;
const float PLANE_EPS = 1e-4;
const int   BOUNCES   = 8;

const float WATER_Y         = 0.0;
const float LAKE_HALF       = 2000.0;  
const float LAKE_FADE_START = 1500.0;   
const vec3  WATER_ALBEDO    = vec3(0.035, 0.075, 0.145);
const float WATER_AMBIENT   = 0.65;   
const float WATER_DIFF_RANGE = 0.35;  
const vec3  WATER_F0        = vec3(0.08);         
const float WATER_NORMAL_STR = 0.55; 
const vec3  WATER_REFL_TINT  = vec3(0.673, 0.723, 0.827);  
const float WATER_REFL_ATTEN = 0.88;

const float RIPPLE_MAX_AGE = 5.0;
const float RIPPLE_SPEED   = 0.145;   
const float RIPPLE_DECAY   = 0.62;    
const float RIPPLE_OUTPUT  = 0.35;    

const vec3  SKY_DARK        = vec3(0.006, 0.010, 0.030);
const vec3  SKY_BRIGHT      = vec3(0.020, 0.035, 0.075);
const float STAR_GRID       = 54.0;   
const float STAR_DISC       = 0.10;  
const float STAR_POWER      = 8.5;    
const float STAR_INTENSITY  = 1.6;    
const vec3  STAR_COOL       = vec3(0.85, 0.92, 1.0);
const vec3  STAR_WARM       = vec3(1.0, 0.9, 0.7);

const float SPHERE_F0_BASE     = 0.72;
const float SPHERE_F0_COLOR    = 0.80;
const float SPHERE_AMBIENT     = 0.34;
const float SPHERE_DIFF_GAIN   = 0.90;
const float SPHERE_EMIT        = 0.30;
const vec3  SPHERE_SKY_FILL    = vec3(0.10, 0.13, 0.18);
const float SPHERE_SKY_MIN     = 0.55;
const float SPHERE_SKY_RANGE   = 0.45;
const float SPHERE_SPEC_POWER  = 96.0;
const float SPHERE_SPEC_GAIN   = 0.45;
const float SPHERE_FRESNEL_DAMP = 0.72;
const float SPHERE_BOUNCE_MIX   = 0.30;
const float SPHERE_BOUNCE_TINT  = 0.92;

const vec3  MOON_SUN_DIR     = vec3(-0.35, 0.68, -0.62);
const float MOON_ROUGHNESS   = 0.75;
const float MOON_AMBIENT     = 0.80;
const float MOON_DIFF_GAIN   = 1.40;
const float MOON_LIMB_POWER  = 0.40;
const float MOON_SELF_LIGHT  = 0.30;

float hashf(float x) { return fract(sin(x) * 43758.5453); }
float hash12(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 hash22(vec2 p) {
  return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}

float noise2d(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  // quintic Hermite for smoother gradients (avoids blocky artifacts)
  f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  float a = hash12(i),              b = hash12(i + vec2(1, 0));
  float c = hash12(i + vec2(0, 1)), d = hash12(i + vec2(1, 1));
  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// Fractal Brownian Motion with configurable octaves
float fbm(vec2 p, int octaves) {
  float v = 0.0, a = 0.5;
  mat2 rot = mat2(0.8, 0.6, -0.6, 0.8);
  for (int i = 0; i < octaves; i++) {
    v += a * noise2d(p);
    p = rot * p * 2.03;
    a *= 0.49;
  }
  return v;
}
vec3 moonAlbedo(vec3 n) {
  vec2 uv = vec2(atan(n.z, n.x) / (2.0 * PI) + 0.5, asin(clamp(n.y, -1.0, 1.0)) / PI + 0.5);

  // moon Maria effect 
  float maria = fbm(uv * 4.0 + vec2(0.3, 0.7), 8);
  maria = smoothstep(0.50, 0.68, maria); // high threshold = small maria
  float maria2 = fbm(uv * 7.0 + vec2(1.8, 3.2), 6);
  maria = max(maria, smoothstep(0.56, 0.70, maria2) * 0.4);

  vec3 highland = vec3(0.82, 0.80, 0.78);
  vec3 mariCol  = vec3(0.48, 0.47, 0.46);

  vec3 base = mix(highland, mariCol, maria);

  // moon surface 
  float d1 = fbm(uv * 8.0 + vec2(2.1, 1.4), 6);
  base *= 1.0 - smoothstep(0.60, 0.78, d1) * 0.10;

  float d2 = fbm(uv * 20.0 + vec2(5.2, 4.8), 6);
  base *= 1.0 - smoothstep(0.62, 0.80, d2) * 0.08;

  float d3 = fbm(uv * 45.0 + vec2(11.0, 3.0), 5);
  base *= 1.0 - smoothstep(0.63, 0.82, d3) * 0.06;

  // moon glow
  float rayNoise = fbm(uv * 24.0 + vec2(7.7, 2.3), 6);
  float rays = pow(smoothstep(0.52, 0.78, rayNoise), 2.0) * (1.0 - maria) * 0.16;
  float ray2 = fbm(uv * 50.0 + vec2(13.1, 8.4), 5);
  rays += pow(smoothstep(0.55, 0.80, ray2), 2.5) * (1.0 - maria) * 0.08;
  base += vec3(0.88, 0.86, 0.82) * rays;

  float tintNoise = fbm(uv * 10.0 + vec2(3.3, 5.5), 5);
  base += vec3(-0.020, -0.012, 0.030) * maria * tintNoise;
  base += vec3(0.010, 0.005, -0.010) * (1.0 - maria) * tintNoise;

  // moon surface texture
  float reg1 = fbm(uv * 80.0 + vec2(17.3, 9.1), 5);
  float reg2 = fbm(uv * 200.0 + vec2(41.7, 23.5), 4);
  float reg3 = fbm(uv * 450.0 + vec2(67.3, 51.2), 3);
  base *= 0.92 + 0.08 * reg1 + 0.05 * reg2 + 0.03 * reg3;

  float rough = fbm(uv * 130.0 + vec2(29.1, 17.3), 4);
  base += vec3(0.04, 0.038, 0.035) * (1.0 - maria) * (rough - 0.5);

  return clamp(base, 0.0, 1.0);
}

// math lol
bool sphIsect(vec3 ro, vec3 rd, vec3 c, float r, out float t, out vec3 n) {
  vec3 oc = ro - c;
  float b = dot(oc, rd);
  float h = b * b - dot(oc, oc) + r * r;
  if (h < 0.0) return false;
  h = sqrt(h);
  t = -b - h;
  if (t < RAY_EPS) t = -b + h;
  if (t < RAY_EPS) return false;
  n = normalize(ro + rd * t - c);
  return true;
}

// same for the water 
bool planeIsect(vec3 ro, vec3 rd, float y, out float t) {
  if (abs(rd.y) < PLANE_EPS) return false;
  t = (y - ro.y) / rd.y;
  return t > RAY_EPS;
}

// water circles 
vec2 rippleNormalXZ(vec2 p, float t) {
  vec2 g = vec2(0.0);
  for (int i = 0; i < 12; ++i) {
    // x, y 2D coordinates on water plane, z timestap and w amplitude
    vec4 r = ripples[i];
    if (r.x < 0.0) continue;

    float age = t - r.z;
    if (age < 0.0 || age > RIPPLE_MAX_AGE) continue;

    vec2 uv  = p / 80.0 + 0.5;
    vec2 d   = uv - r.xy;

    float len = length(d);
    if (len < PLANE_EPS) continue;

    float radius = age * RIPPLE_SPEED;
    float travel = len - radius;

    // max curr distance 
    float env  = exp(-abs(travel) * (20.0 + age * 2.8));

    // layer the waves magic 
    float wave = (sin(travel * 128.0 - age * 5.8) + 0.55 * sin(travel * 216.0 - age * 8.9))
                 * env * 0.75 + sin(len * 150.0 - age * 6.2) * exp(-len * (7.0 + age * 1.1)) * 0.25;
    float fade = exp(-age * RIPPLE_DECAY) * r.w;
    g += (d / len) * (fade * wave) * RIPPLE_OUTPUT;
  }
  return g;
}

vec3 starfield(vec3 rd, float blur) {
  // normalize rays for the sky
  vec3 sd  = normalize(rd);
  // vertical gradient 
  vec3 sky = mix(SKY_DARK, SKY_BRIGHT, clamp(sd.y * 0.6 + 0.5, 0.0, 1.0));
  float angle = atan(sd.z, sd.x);
 
  // mountains and atmosphere effect 
  float base = noise2d(vec2(angle * 2.5, 0.0)) * 0.04;
  
  float m1 = base + pow(noise2d(vec2(angle * 7.0, 1.0)), 2.5) * 0.24;
  float m2 = base * 0.6 + pow(noise2d(vec2(angle * 15.0 + 4.0, 2.0)), 2.0) * 0.16;
  float m3 = base * 0.3 + pow(noise2d(vec2(angle * 28.0 + 8.0, 3.0)), 1.5) * 0.08;

  vec3 ink1 = mix(sky, vec3(0.10, 0.11, 0.14), smoothstep(-0.02, 0.15, sd.y));
  vec3 ink2 = mix(sky, vec3(0.05, 0.06, 0.075), smoothstep(-0.01, 0.10, sd.y));
  vec3 ink3 = mix(sky, vec3(0.02, 0.025, 0.035), smoothstep(0.00, 0.06, sd.y));

  float isM1 = smoothstep(m1 + 0.003, m1 - 0.003, sd.y);
  float isM2 = smoothstep(m2 + 0.002, m2 - 0.002, sd.y);
  float isM3 = smoothstep(m3 + 0.001, m3 - 0.001, sd.y);
  
  // mist at horizon
  float mistNoise = noise2d(vec2(angle * 4.0 - time * 0.03, time * 0.02));
  float mistDens  = smoothstep(0.08, -0.04, sd.y) * (0.3 + 0.7 * mistNoise);
  vec3 mistColor  = vec3(0.07, 0.08, 0.10);

  if (blur >= 1.0) {
    vec3 refSky = mix(sky, ink1, isM1);
    refSky = mix(refSky, ink2, isM2);
    refSky = mix(refSky, ink3, isM3);
    return mix(refSky, mistColor, mistDens);
  }

  // project clouds over the camera 
  vec2 cloudUV = sd.xz / (max(sd.y, 0.0) + 0.15);
  float nC = noise2d(cloudUV * 1.5 + time * 0.012) * 0.5 + noise2d(cloudUV * 3.5 - time * 0.008) * 0.25;
  float cloudDens = smoothstep(0.35, 0.65, nC) * smoothstep(0.05, 0.25, sd.y);
  vec3 cloudColor = vec3(0.035, 0.05, 0.07); 

  vec3 baseSky = mix(sky, cloudColor, cloudDens);

  // get random value for each grid cell for offset 
  float fade = smoothstep(-0.15, 0.45, sd.y);
  vec2  uv   = sd.xz / max(sd.y * 0.5 + 0.6, 0.08);
  vec2  grid = floor(uv * STAR_GRID);
  float r1   = hashf(grid.x * 12.13 + grid.y * 7.91);
  float r2   = hashf(grid.x *  5.11 + grid.y * 3.17);
  vec2  cell = fract(uv * STAR_GRID) - vec2(r1, r2);

  // different starts luminosity
  float d    = length(cell);
  float star = smoothstep(STAR_DISC, 0.0, d) * pow(r1, STAR_POWER) * fade;
  vec3  tint = mix(STAR_COOL, STAR_WARM, r2);
  
  // compute final
  vec3 finalSky = baseSky + tint * star * STAR_INTENSITY * (1.0 - cloudDens);
  finalSky = mix(finalSky, ink1, isM1);
  finalSky = mix(finalSky, ink2, isM2);
  finalSky = mix(finalSky, ink3, isM3);
  return mix(finalSky, mistColor, mistDens);
}

vec3 applyCherryBlossoms(vec3 color, vec2 ndc, float ratio, float t) {
  // time scene 
  if (t <= 90.0 || t >= 125.0) return color;
  float tB = t - 90.0;
  float fadeB = smoothstep(90.0, 94.0, t) * (1.0 - smoothstep(121.0, 125.0, t));

  vec2 cuv = ndc * vec2(1.0, ratio);
  float petals = 0.0;
  vec3 petalColor = vec3(0.0);
  
  // three layers of petals 
  for (int i = 0; i < 3; i++) {
    // parallax 
    float fi = float(i);
    vec2 pUV = cuv * (5.5 + fi * 3.2);

    // falling animation
    float sway = sin(tB * (1.2 + fi * 0.5) + fi * 3.0) + sin(tB * 0.7 + fi * 5.0) * 0.6; 
    pUV.y += tB * (1.1 + fi * 0.4); 
    pUV.x += tB * (1.3 + fi * 0.7) + sway * 1.5; 
    
    vec2 grid = floor(pUV);
    vec2 cell = fract(pUV) - 0.5;
    
    // petals density 
    float r = hashf(grid.x * 13.3 + grid.y * 27.1 + fi * 9.9);
    if (r > 0.985) {
      cell.x += sin(tB * 2.0 + r * 15.0) * 0.15;
      cell.y += cos(tB * 2.3 + r * 11.0) * 0.15;
      
      // shape 
      float rot = -sway * 0.6 + sin(tB * 3.0 + r * 20.0) * (0.4 + r * 0.4); 
      float cR = cos(rot), sR = sin(rot);
      vec2 p = mat2(cR, -sR, sR, cR) * cell;
      
      float squish = 4.0 + r * 2.0; 
      float dP = length(p * vec2(2.5, squish + (squish - 1.0) * p.y));
      float mask = smoothstep(0.25, 0.15, dP);
      
      if (mask > 0.0) {
        petals += mask;
        vec3 col = mix(vec3(0.9, 0.5, 0.65), vec3(1.0, 0.9, 0.95), r);
        col *= (0.7 + 0.3 * (1.0 - fi / 2.0));
        petalColor = mix(petalColor, col, mask / max(petals, 1e-3));
      }
    }
  }
  
  if (petals > 0.0) {
    return mix(color, petalColor, min(petals, 1.0) * fadeB);
  }
  return color;
}

vec3 addFireflies(vec3 accum, vec3 throughput, vec3 ro, vec3 rd, float tHit, float t) {
  vec3 glowSum = vec3(0.0);
  // movement 
  for (int i = 0; i < 3; ++i) {
    float fi = float(i);
    float side = (fi > 0.5) ? 1.0 : -1.0; 
    vec3 fpos = vec3(
      side * (14.0 + sin(t * 0.3 + fi * 2.0) * 5.0),
      0.6 + sin(t * 0.9 + fi * 1.7) * 0.4,
      cos(t * 0.25 + fi * 3.1) * 12.0 - 10.0
    );

    // ray to point 
    vec3 L = fpos - ro;
    float tProj = dot(L, rd);
    
    // volumetric light 
    if (tProj > 0.0 && tProj < tHit) {
      float dist = length(L - rd * tProj);
      float glow = 0.005 / (dist * dist + 0.01);
      glow *= 0.5 + 0.5 * sin(t * 2.5 + fi * 5.0); 
      glowSum += vec3(0.6, 1.0, 0.3) * glow; 
    }
  }
  return accum + throughput * glowSum;
}

struct Hit {
  int  kind;    /* 0-2: spheres, 3: moon, 4: water, -1: miss */
  float t;
  vec3 n;
  vec3 albedo;
  vec3 f0;
};

// find closest intersection
Hit traceOne(vec3 ro, vec3 rd) {
  Hit h;
  h.kind = -1; h.t = 1e30;
  h.n = vec3(0.0); h.albedo = vec3(0.0); h.f0 = vec3(0.0);
  float t; vec3 n;

  for (int s = 0; s < 3; ++s) {
    if (sphereRadii[s] > RAY_EPS && sphIsect(ro, rd, spherePos[s], sphereRadii[s], t, n) && t < h.t) {
      h.kind   = s; h.t = t; h.n = n;
      h.albedo = sphereColors[s];
      h.f0     = mix(vec3(SPHERE_F0_BASE), sphereColors[s], SPHERE_F0_COLOR);
    }
  }

  if (sphIsect(ro, rd, moonPos, moonRadius, t, n) && t < h.t) {
    h.kind   = 3; h.t = t; h.n = n;
    h.albedo = moonAlbedo(n);
    h.f0     = vec3(0.02);
  }

  if (rd.y < 0.0 && planeIsect(ro, rd, WATER_Y, t) && t < h.t) {
    vec3  p = ro + rd * t;
    float extent = max(abs(p.x), abs(p.z));
    if (extent < LAKE_HALF) {
      vec2 g = vec2(0.0);
      if (extent < 100.0) g = rippleNormalXZ(p.xz, time);
      h.kind   = 4; h.t = t;
      // tilt to gradient for ripples
      h.n      = normalize(vec3(-g.x * WATER_NORMAL_STR, 1.0, -g.y * WATER_NORMAL_STR));
      h.albedo = WATER_ALBEDO;
      h.f0     = WATER_F0;
    }
  }
  return h;
}

void main() {
  float ratio = dim.y / dim.x;
  vec3 fwd   = normalize(camTarget - cameraPos);
  vec3 right = normalize(cross(fwd, vec3(0.0, 1.0, 0.0)));
  vec3 up    = cross(right, fwd);
  vec2 ndc   = vsoTexCoord * 2.0 - 1.0;
  vec3 rd    = normalize(fwd + right * ndc.x + up * ndc.y * ratio);
  vec3 ro    = cameraPos;

  // first ray (mainly sky)
  Hit h0 = traceOne(ro, rd);
  if (h0.kind < 0) {
    vec3 skyCol = starfield(rd, 0.0);
    // Moon glow halo — tight subtle aura just around the edge
    vec3 toMoon = normalize(moonPos - ro);
    float moonAngle = max(dot(rd, toMoon), 0.0);
    float moonDist = length(moonPos - ro);
    float angularR = moonRadius / moonDist;
    float glow1 = pow(moonAngle, max(800.0 / (angularR * 50.0), 80.0)) * 0.25;
    float glow2 = pow(moonAngle, max(300.0 / (angularR * 50.0), 30.0)) * 0.06;
    skyCol += vec3(0.80, 0.83, 0.90) * (glow1 + glow2);
    skyCol = addFireflies(skyCol, vec3(1.0), ro, rd, 1e30, time);
    skyCol = applyCherryBlossoms(skyCol, ndc, ratio, time);
    fragColor = vec4(skyCol, 1.0);
    return;
  }
  
  // bouncing loop for objs
  vec3 accum     = vec3(0.0);
  vec3 throughput = vec3(1.0);
  vec3 cro = ro;
  vec3 crd = rd;
  Hit  h   = h0;
  float skyBlur = 0.0;

  for (int b = 0; b < BOUNCES; ++b) {
    accum = addFireflies(accum, throughput, cro, crd, h.t, time);

    // cray light math 
    vec3  p        = cro + crd * h.t;
    vec3  ld       = normalize(moonPos - p);
    float diff     = max(dot(h.n, ld), 0.0);
    float cosTheta = max(dot(-crd, h.n), 0.0);
    vec3  F        = h.f0 + (vec3(1.0) - h.f0) * pow(1.0 - cosTheta, 5.0);

    // spheres 
    if (h.kind >= 0 && h.kind < 3) {
      vec3 skyFill = SPHERE_SKY_FILL * (SPHERE_SKY_MIN + SPHERE_SKY_RANGE * clamp(h.n.y, 0.0, 1.0));
      vec3 base = h.albedo * (SPHERE_AMBIENT + SPHERE_DIFF_GAIN * diff) + h.albedo * SPHERE_EMIT + skyFill  * h.albedo;
      vec3 hv = normalize(-crd + ld);
      base += mix(vec3(0.95, 0.97, 1.0), h.albedo, 0.35) * pow(max(dot(h.n, hv), 0.0), SPHERE_SPEC_POWER) * SPHERE_SPEC_GAIN;
      accum      += throughput * base * (vec3(1.0) - F * SPHERE_FRESNEL_DAMP);
      throughput *= mix(F, h.albedo * SPHERE_BOUNCE_TINT, SPHERE_BOUNCE_MIX);
      skyBlur    = 1.0;

    // water 
    } else if (h.kind == 4) {
      // fade edges of lake 
      float fade = smoothstep(LAKE_HALF, LAKE_FADE_START, max(abs(p.x), abs(p.z)));
      vec3 base  = h.albedo * (WATER_AMBIENT + WATER_DIFF_RANGE * diff);
      accum      += throughput * base * (vec3(1.0) - F * SPHERE_FRESNEL_DAMP) * fade;
      throughput *= WATER_REFL_TINT * F * WATER_REFL_ATTEN;
      skyBlur    = 0.0;

    // moon — physically-based lunar shading
    } else {
      vec3  sunDir = normalize(MOON_SUN_DIR);
      float NdotL  = dot(h.n, sunDir);
      float NdotV  = max(dot(h.n, -crd), 0.0);

      // Oren-Nayar diffuse
      float sigma2 = MOON_ROUGHNESS * MOON_ROUGHNESS;
      float A_ON = 1.0 - 0.5 * sigma2 / (sigma2 + 0.33);
      float B_ON = 0.45 * sigma2 / (sigma2 + 0.09);
      float thetaI = acos(clamp(NdotL, -1.0, 1.0));
      float thetaR = acos(clamp(NdotV, 0.0, 1.0));
      float alpha_ON = max(thetaI, thetaR);
      float beta_ON  = min(thetaI, thetaR);

      // approximate cos(phi_i - phi_r)
      vec3 projL = normalize(sunDir - h.n * NdotL);
      vec3 projV = normalize(-crd - h.n * NdotV);
      float cosDeltaPhi = max(dot(projL, projV), 0.0);
      float orenNayar = A_ON + B_ON * cosDeltaPhi * sin(alpha_ON) * tan(beta_ON);

      float terminator = smoothstep(-0.08, 0.15, NdotL);

      // Diffuse illumination
      float diffuse = max(NdotL, 0.0) * orenNayar * terminator;

      // Lommel-Seeliger approximation
      float limbFactor = NdotL / max(NdotL + NdotV, 0.001);
      limbFactor = mix(limbFactor, 1.0, MOON_LIMB_POWER);

      // Earthshine
      float earthshine = max(-NdotL, 0.0) * 0.008;
      vec3  earthshineColor = vec3(0.35, 0.45, 0.55) * earthshine;

      vec3 color = h.albedo * (MOON_AMBIENT + diffuse * limbFactor * MOON_DIFF_GAIN);
      color += h.albedo * MOON_SELF_LIGHT;
      color += earthshineColor * h.albedo;

      float limb = 1.0 - NdotV;
      float atmosGlow = pow(limb, 2.5) * 0.50 * max(terminator, 0.3);
      color += vec3(0.80, 0.85, 0.95) * atmosGlow;

      float terminatorGlow = exp(-pow(NdotL - 0.02, 2.0) * 400.0) * 0.03;
      color += vec3(0.8, 0.6, 0.3) * terminatorGlow * h.albedo;

      accum += throughput * max(color, vec3(0.0));
      throughput = vec3(0.0);
      break;
    }
    
    // if not mmoon bounce and continue 
    cro = p + h.n * (RAY_EPS * 3.0);
    crd = reflect(crd, h.n);
    h   = traceOne(cro, crd);
    if (h.kind < 0) {
      accum = addFireflies(accum, throughput, cro, crd, 1e30, time);
      accum += throughput * starfield(crd, skyBlur);
      throughput = vec3(0.0);
      break;
    }
  }

  if (throughput.r + throughput.g + throughput.b > 0.0) accum += throughput * starfield(crd, skyBlur);

  accum = applyCherryBlossoms(accum, ndc, ratio, time);
  fragColor = vec4(accum, 1.0);
}
