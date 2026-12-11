/**
 * @file web/js/physics-core.js
 * @brief Real-time 3D raymarched volumetric glass & optical physics engine for KokoOS.
 *
 * Renders a studio-lit 3D signed-distance-field (SDF) borosilicate glass sculpture
 * with bounding-ellipsoid early exit, tetrahedron normals, Schlick Fresnel edge
 * catchlights, true 3D chromatic-dispersion refraction, Beer-Lambert absorption,
 * dual softbox specular highlights, domain-warped FBM caustic silk, and continuous
 * 5-scene morphing (`0.0 -> 4.0`). Falls back to a clean 2D soft-glass renderer
 * when WebGL context creation is unavailable.
 */

/** @brief Maximum active flow pulses in Scene 3 laminar waveguide. */
const MAX_PULSES = 6;

/** @brief Vertex shader mapping a fullscreen quad to top-down normalized UVs. */
const VERTEX_SHADER_SRC = `
attribute vec2 a_pos;
varying vec2 v_uv;

void main() {
  v_uv = vec2(a_pos.x * 0.5 + 0.5, 0.5 - a_pos.y * 0.5);
  gl_Position = vec4(a_pos, 0.0, 1.0);
}
`;

/** @brief Fragment shader implementing 3D raymarched glass optics across 5 scenes. */
const FRAGMENT_SHADER_SRC = `
precision highp float;

varying vec2 v_uv;

uniform float u_time;
uniform float u_aspect;
uniform float u_progress;
uniform float u_massRatio;
uniform float u_bootProgress;
uniform float u_themeMix;
uniform vec2 u_pointer;
uniform vec4 u_ripple;
uniform vec4 u_pulses[6];

/* ---- Math & SDF Primitives ---- */

mat2 rot2(float a) {
  float c = cos(a);
  float s = sin(a);
  return mat2(c, -s, s, c);
}

float smin(float a, float b, float k) {
  float h = clamp(0.5 + 0.5 * (b - a) / max(k, 0.0001), 0.0, 1.0);
  return mix(b, a, h) - k * h * (1.0 - h);
}

float sceneWeight(float p, float idx) {
  return 1.0 - smoothstep(0.0, 1.0, abs(p - idx));
}

float sdTorus(vec3 p, vec2 t) {
  vec2 q = vec2(length(p.xz) - t.x, p.y);
  return length(q) - t.y;
}

float sdCapsuleX(vec3 p, float halfLen, float r) {
  p.x -= clamp(p.x, -halfLen, halfLen);
  return length(p) - r;
}

vec2 intersectEllipsoid(vec3 ro, vec3 rd, vec3 rad) {
  vec3 o = ro / rad;
  vec3 d = rd / rad;
  float a = dot(d, d);
  float b = dot(o, d);
  float c = dot(o, o) - 1.0;
  float h = b * b - a * c;
  if (h < 0.0) {
    return vec2(-1.0);
  }
  float s = sqrt(h);
  return vec2(max((-b - s) / a, 0.05), min((-b + s) / a, 6.5));
}

/* ---- Procedural Value Noise & Domain-Warped Caustic FBM ---- */

float hash21(vec2 p) {
  p = fract(p * vec2(123.34, 456.21));
  p += dot(p, p + 45.32);
  return fract(p.x * p.y);
}

float vnoise(vec2 p) {
  vec2 i = floor(p);
  vec2 f = fract(p);
  vec2 u = f * f * (3.0 - 2.0 * f);
  float a = hash21(i);
  float b = hash21(i + vec2(1.0, 0.0));
  float c = hash21(i + vec2(0.0, 1.0));
  float d = hash21(i + vec2(1.0, 1.0));
  return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float causticSilk(vec2 p) {
  vec2 q = vec2(
    vnoise(p * 1.35 + vec2(u_time * 0.07, -u_time * 0.05)),
    vnoise(p * 1.35 + vec2(5.2 - u_time * 0.06, 1.3 + u_time * 0.04))
  );
  float f = vnoise(p * 1.9 + q * 1.65 + vec2(u_time * 0.04, 0.0));
  float rib = 1.0 - abs(f * 2.0 - 1.0);
  return pow(clamp(rib, 0.0, 1.0), 2.4);
}

/* ---- Interactive Ripple Wave ---- */

float evalRippleWave(vec3 p) {
  float age = u_ripple.z;
  if (age <= 0.0 || age >= 1.8) {
    return 0.0;
  }
  vec2 rScreen = vec2(u_ripple.x - 0.5, 0.5 - u_ripple.y) * vec2(u_aspect, 1.0);
  vec3 rOrigin = vec3(rScreen * 1.65, 0.25);
  float dist = length(p - rOrigin) - age * 1.45;
  float env = exp(-dist * dist * 16.0) * exp(-age * 2.05) * u_ripple.w;
  return env * cos(dist * 22.0);
}

float evalBackdropRipple(vec2 screenUv) {
  float age = u_ripple.z;
  if (age <= 0.0 || age >= 1.8) {
    return 0.0;
  }
  vec2 center = vec2(u_ripple.x - 0.5, 0.5 - u_ripple.y) * vec2(u_aspect, 1.0);
  float dist = length(screenUv - center) - age * 0.92;
  float env = exp(-dist * dist * 78.0) * exp(-age * 1.95) * u_ripple.w;
  return env;
}

/* ---- 5-Scene 3D Optical Glass Sculpture SDF ---- */

float mapScene(
  vec3 p,
  float w0,
  float w1,
  float w2,
  float w3,
  float w4
) {
  float ripple = evalRippleWave(p) * 0.016;
  vec3 pullTarget = vec3(u_pointer.x * 0.36, -u_pointer.y * 0.26, 0.42);
  float pullMask = exp(-dot(p - pullTarget, p - pullTarget) * 2.6);

  /* Scene 0: Minimalist twisted liquid-crystal torus + floating orbital droplet */
  float d0 = 0.0;
  if (w0 > 0.001) {
    vec3 q = p;
    q.xz = rot2(u_time * 0.21 + u_pointer.x * 0.24) * q.xz;
    q.yz = rot2(0.54 + sin(u_time * 0.29) * 0.14 - u_pointer.y * 0.18) * q.yz;

    float theta = atan(q.z, q.x + 0.00001);
    vec2 ring = vec2(length(q.xz) - 0.49, q.y);
    ring = rot2(theta * 1.5 + u_time * 0.34) * ring;
    float dTorus = length(ring * vec2(1.0, 1.26)) - 0.158;
    float harmonic = 0.009 * sin(theta * 3.0 - u_time * 1.15)
                   + 0.005 * cos(q.y * 7.5 + u_time * 1.4);

    vec3 orbPos = vec3(
      cos(u_time * 0.58) * 0.72,
      sin(u_time * 0.74) * 0.36,
      sin(u_time * 0.58) * 0.42
    );
    float dOrb = length(p - orbPos) - 0.088;
    d0 = smin(dTorus + harmonic - pullMask * 0.018, dOrb, 0.14) + ripple;
  }

  /* Scene 1: Concentric glass shells & satellites dissolving into a pure crystal orb */
  float d1 = 0.0;
  if (w1 > 0.001) {
    float satMask = smoothstep(0.03, 0.92, u_massRatio);
    float coreR = mix(0.29, 0.42, u_massRatio);
    float dCore = length(p) - coreR;

    if (satMask > 0.005) {
      vec3 q1 = p;
      q1.xz = rot2(u_time * 0.32 + u_pointer.x * 0.22) * q1.xz;
      q1.xy = rot2(0.42 + sin(u_time * 0.24) * 0.16) * q1.xy;
      float ringR = mix(0.32, 0.67, satMask);
      float dShellRing = sdTorus(q1, vec2(ringR, 0.042 * satMask + 0.005));

      float spread = mix(0.24, 0.64, satMask);
      float satR = 0.105 * satMask + 0.002;
      vec3 sA = vec3(cos(u_time * 0.82), sin(u_time * 0.65) * 0.62, sin(u_time * 0.82)) * spread;
      vec3 sB = vec3(cos(u_time * 0.68 + 2.1), sin(u_time * 0.91 + 2.1) * 0.58, sin(u_time * 0.68 + 2.1)) * (spread * 0.96);
      vec3 sC = vec3(cos(u_time * 0.74 + 4.2), sin(u_time * 0.57 + 4.2) * 0.66, sin(u_time * 0.74 + 4.2)) * (spread * 1.04);
      float dSats = min(length(p - sA), min(length(p - sB), length(p - sC))) - satR;

      float dHalo = smin(dShellRing, dSats, 0.07 * satMask + 0.005);
      d1 = smin(dCore, dHalo, 0.08 * satMask + 0.005);
    } else {
      d1 = dCore;
    }
    d1 += ripple - pullMask * 0.014;
  }

  /* Scene 2: Sleek horizontal 3D glass optical ribbon & travelling boot lens */
  float d2 = 0.0;
  if (w2 > 0.001) {
    float waveY = 0.036 * sin(p.x * 2.4 - u_time * 1.8) * exp(-abs(p.x) * 0.35);
    float taper = smoothstep(1.92, 0.72, abs(p.x));
    vec3 q2 = vec3(p.x, (p.y - waveY) * 1.55, p.z * 0.92);
    q2.yz = rot2(sin(p.x * 1.1 + u_time * 0.45) * 0.26) * q2.yz;
    float dRibbon = sdCapsuleX(q2, 1.72, 0.055 * taper + 0.014);

    float flareX = mix(-1.38, 1.38, clamp(u_bootProgress, 0.0, 1.0));
    float flareY = 0.036 * sin(flareX * 2.4 - u_time * 1.8) * exp(-abs(flareX) * 0.35);
    vec3 flarePos = vec3(flareX, flareY, 0.0);
    float dFlareLens = length((p - flarePos) * vec3(0.76, 1.24, 1.12)) - 0.132;
    d2 = smin(dRibbon, dFlareLens, 0.13) + ripple;
  }

  /* Scene 3: Tranquil 3D glass waveguide tube with internal IPC packet nodes */
  float d3 = 0.0;
  if (w3 > 0.001) {
    float bendY = 0.028 * sin(p.x * 1.35 + u_time * 0.55) * exp(-abs(p.x) * 0.25);
    float tubeTaper = smoothstep(1.98, 1.12, abs(p.x));
    vec3 q3 = vec3(p.x, p.y - bendY, p.z);
    float dTube = sdCapsuleX(q3, 1.82, 0.088 * tubeTaper + 0.018);

    for (int i = 0; i < 6; i++) {
      vec4 pulse = u_pulses[i];
      if (pulse.z > 0.0) {
        float px = (pulse.x - 0.5) * 3.15;
        float py = (0.5 - pulse.y) * 0.45 + 0.028 * sin(px * 1.35 + u_time * 0.55) * exp(-abs(px) * 0.25);
        float life = smoothstep(0.0, 0.14, pulse.z) * (1.0 - smoothstep(2.6, 4.4, pulse.z));
        vec3 pPos = vec3(px, py, 0.0);
        float dNode = length((p - pPos) * vec3(0.66, 1.18, 1.18)) - (0.092 * life + 0.01);
        dTube = smin(dTube, dNode, 0.065);
      }
    }
    d3 = dTube + ripple;
  }

  /* Scene 4: Peaceful wide clearing with distant gentle crystal droplets */
  float d4 = 0.0;
  if (w4 > 0.001) {
    vec3 b1 = vec3(-0.78 + 0.06 * sin(u_time * 0.24), -0.22 + 0.05 * cos(u_time * 0.21), -0.32);
    vec3 b2 = vec3(0.82 + 0.05 * cos(u_time * 0.19), 0.26 + 0.05 * sin(u_time * 0.26), -0.36);
    d4 = min(length(p - b1) - 0.18, length(p - b2) - 0.14) + ripple * 0.5;
  }

  return d0 * w0 + d1 * w1 + d2 * w2 + d3 * w3 + d4 * w4;
}

vec3 calcNormal(vec3 p, float w0, float w1, float w2, float w3, float w4) {
  const float e = 0.0018;
  vec2 k = vec2(1.0, -1.0);
  return normalize(
    k.xyy * mapScene(p + k.xyy * e, w0, w1, w2, w3, w4) +
    k.yyx * mapScene(p + k.yyx * e, w0, w1, w2, w3, w4) +
    k.yxy * mapScene(p + k.yxy * e, w0, w1, w2, w3, w4) +
    k.xxx * mapScene(p + k.xxx * e, w0, w1, w2, w3, w4)
  );
}

/* ---- Procedural Studio Environment (Caustic Silk, Bokeh Motes & Softboxes) ---- */

vec3 evalStudioEnv(
  vec3 dir,
  vec2 screenUv,
  float w2,
  float w3,
  float w4,
  float isGlassRay
) {
  /* Palette anchors: Obsidian void vs Blueprint daylight */
  vec3 obsBgBot = vec3(0.016, 0.022, 0.039);
  vec3 obsBgTop = vec3(0.039, 0.067, 0.145);
  vec3 bpBgBot  = vec3(0.914, 0.925, 0.945);
  vec3 bpBgTop  = vec3(0.969, 0.973, 0.953);

  vec3 obsCyan  = vec3(0.843, 0.933, 1.000);
  vec3 obsLav   = vec3(0.937, 0.820, 1.000);
  vec3 bpSapph  = vec3(0.114, 0.306, 0.847);
  vec3 bpIndigo = vec3(0.396, 0.216, 0.918);

  float skyMix = clamp(dir.y * 0.5 + 0.5, 0.0, 1.0);
  vec3 baseObs = mix(obsBgBot, obsBgTop, smoothstep(0.05, 0.95, skyMix));
  vec3 baseBp  = mix(bpBgBot, bpBgTop, smoothstep(0.05, 0.95, skyMix));
  vec3 col = mix(baseObs, baseBp, u_themeMix);

  vec3 accentA = mix(obsCyan, bpSapph, u_themeMix);
  vec3 accentB = mix(obsLav, bpIndigo, u_themeMix);

  /* Domain-warped FBM caustic silk curtains */
  vec2 silkUv = dir.xy * 1.45 + vec2(dir.z * 0.35, 0.0);
  float silk = causticSilk(silkUv);
  float silkGlow = silk * mix(0.13, 0.085, u_themeMix) * mix(1.0, 1.45, isGlassRay);
  vec3 silkTint = mix(accentA, accentB, clamp(0.5 + 0.5 * dir.x, 0.0, 1.0));
  vec3 obsSilk = col + silkTint * silkGlow;
  vec3 bpSilk = col - (vec3(1.0) - silkTint) * silkGlow * 0.62;
  col = mix(obsSilk, bpSilk, u_themeMix);

  /* Soft depth-of-field out-of-focus studio light motes */
  vec2 m1 = vec2(-0.46, 0.24) + vec2(sin(u_time * 0.16), cos(u_time * 0.14)) * 0.05;
  vec2 m2 = vec2(0.52, -0.18) + vec2(cos(u_time * 0.13), sin(u_time * 0.18)) * 0.06;
  vec2 m3 = vec2(0.12, 0.42) + vec2(sin(u_time * 0.11), -cos(u_time * 0.15)) * 0.04;
  float bokeh = exp(-dot(dir.xy - m1, dir.xy - m1) * 5.5) * 0.55
              + exp(-dot(dir.xy - m2, dir.xy - m2) * 4.8) * 0.48
              + exp(-dot(dir.xy - m3, dir.xy - m3) * 6.4) * 0.42;
  float bokehGain = mix(0.16, 0.09, u_themeMix) * (1.0 + w4 * 0.65);
  col += mix(accentA, accentB, 0.42) * bokeh * bokehGain;

  /* Crisp studio softbox area-light strips (sampled cleanly by refracted & reflected rays) */
  if (isGlassRay > 0.5) {
    /* Key overhead-left softbox bar */
    vec2 kPos = dir.xy - vec2(-0.38, 0.52);
    float kBox = smoothstep(0.24, 0.03, abs(kPos.x * 0.72 + kPos.y * 0.68))
               * smoothstep(0.42, 0.12, length(kPos))
               * smoothstep(-0.2, 0.45, dir.z);

    /* Secondary cool right-rim strip */
    vec2 rPos = dir.xy - vec2(0.56, -0.26);
    float rBox = smoothstep(0.18, 0.02, abs(rPos.x * 0.85 - rPos.y * 0.52))
               * smoothstep(0.46, 0.10, length(rPos));

    vec3 keyStripCol = mix(vec3(0.92, 0.97, 1.0), vec3(1.0), u_themeMix);
    vec3 rimStripCol = mix(obsLav, bpSapph * 0.9, u_themeMix);
    col += keyStripCol * kBox * mix(0.95, 0.65, u_themeMix);
    col += rimStripCol * rBox * mix(0.62, 0.35, u_themeMix);
  }

  /* Subtle Scene 2/3 horizon band */
  float horizonBand = exp(-dir.y * dir.y * 26.0) * (w2 + w3) * 0.55;
  col += accentA * horizonBand * mix(0.12, 0.05, u_themeMix);

  /* Interactive backdrop ripple caustic */
  float rBg = evalBackdropRipple(screenUv);
  col += mix(accentA, accentB, 0.5) * rBg * mix(0.22, 0.10, u_themeMix);

  return col;
}

/* ---- Internal Volumetric Light Packets (Scenes 2 & 3) ---- */

vec3 evalInternalGlow(vec3 p, float w2, float w3) {
  vec3 glow = vec3(0.0);
  vec3 accentA = mix(vec3(0.843, 0.933, 1.0), vec3(0.114, 0.306, 0.847), u_themeMix);
  vec3 accentB = mix(vec3(0.937, 0.820, 1.0), vec3(0.486, 0.227, 0.929), u_themeMix);

  if (w2 > 0.001) {
    float flareX = mix(-1.38, 1.38, clamp(u_bootProgress, 0.0, 1.0));
    float flareY = 0.036 * sin(flareX * 2.4 - u_time * 1.8) * exp(-abs(flareX) * 0.35);
    vec3 flarePos = vec3(flareX, flareY, 0.0);
    float dFlare = length(p - flarePos);
    float flareInt = exp(-dFlare * 5.2) + 0.45 * exp(-dFlare * 2.1);
    glow += mix(accentA, accentB, 0.32) * flareInt * w2 * mix(0.95, 0.55, u_themeMix);
  }

  if (w3 > 0.001) {
    vec3 packetCol = vec3(0.0);
    for (int i = 0; i < 6; i++) {
      vec4 pulse = u_pulses[i];
      if (pulse.z > 0.0) {
        float px = (pulse.x - 0.5) * 3.15;
        float py = (0.5 - pulse.y) * 0.45 + 0.028 * sin(px * 1.35 + u_time * 0.55) * exp(-abs(px) * 0.25);
        float life = smoothstep(0.0, 0.14, pulse.z) * (1.0 - smoothstep(2.6, 4.4, pulse.z));
        vec3 dp = p - vec3(px, py, 0.0);
        float core = exp(-length(dp * vec3(0.85, 1.6, 1.6)) * 6.5);
        float trail = exp(-length((dp + vec3(0.18, 0.0, 0.0)) * vec3(0.45, 2.2, 2.2)) * 5.0);
        packetCol += mix(accentA, accentB, 0.45) * (core + 0.55 * trail) * life;
      }
    }
    glow += packetCol * w3 * mix(0.88, 0.52, u_themeMix);
  }

  return glow;
}

void main() {
  float w0 = 1.0 - smoothstep(0.0, 1.0, u_progress);
  float w1 = sceneWeight(u_progress, 1.0);
  float w2 = sceneWeight(u_progress, 2.0);
  float w3 = sceneWeight(u_progress, 3.0);
  float w4 = smoothstep(3.0, 4.0, u_progress);

  /* World-up screen coordinates */
  vec2 screenUv = vec2(v_uv.x - 0.5, 0.5 - v_uv.y) * vec2(u_aspect, 1.0);

  /* Spring-damped 3D camera parallax orbit around origin (+/- 0.22 rad) */
  float yaw = u_pointer.x * 0.22 + sin(u_time * 0.17) * 0.032;
  float pitch = -u_pointer.y * 0.15 + cos(u_time * 0.14) * 0.022;
  float camDist = 3.25;
  vec3 ro = vec3(
    sin(yaw) * cos(pitch),
    sin(pitch),
    cos(yaw) * cos(pitch)
  ) * camDist;

  vec3 ww = normalize(-ro);
  vec3 uu = normalize(cross(ww, vec3(0.0, 1.0, 0.0)));
  vec3 vv = cross(uu, ww);
  vec3 rd = normalize(screenUv.x * uu + screenUv.y * vv + 1.85 * ww);

  /* Procedural studio background for empty sky and glass compositing */
  vec3 bgCol = evalStudioEnv(rd, screenUv, w2, w3, w4, 0.0);

  /* Tight dynamic bounding-ellipsoid early exit for O(1) empty pixels */
  float needSphere = step(0.001, w0 + w1 + w4);
  float needWide = step(0.001, w2 + w3);
  vec3 boundRad = vec3(
    mix(1.16, 2.38, needWide),
    mix(0.76, 1.12, needSphere),
    mix(0.95, 1.12, needSphere)
  );
  vec2 bounds = intersectEllipsoid(ro, rd, boundRad);

  vec3 col = bgCol;
  float minGlowDist = 10.0;
  vec3 closestPos = ro + rd * 3.25;

  if (bounds.x > 0.0 && bounds.y > bounds.x) {
    float t = bounds.x;
    float tMax = bounds.y;
    bool hit = false;

    for (int i = 0; i < 44; i++) {
      vec3 pos = ro + rd * t;
      float d = mapScene(pos, w0, w1, w2, w3, w4);
      if (d < minGlowDist) {
        minGlowDist = d;
        closestPos = pos;
      }
      if (d < 0.0015) {
        hit = true;
        break;
      }
      t += d * 0.92;
      if (t > tMax) {
        break;
      }
    }

    if (hit) {
      vec3 pos = ro + rd * t;
      vec3 n = calcNormal(pos, w0, w1, w2, w3, w4);
      float ndotv = max(dot(-rd, n), 0.001);

      /* Schlick Fresnel for crisp borosilicate edge catchlights */
      float fresnel = 0.045 + 0.955 * pow(1.0 - ndotv, 4.0);

      /* Interior thickness estimate for Beer-Lambert absorption & 2nd-surface bend */
      float dInner = abs(mapScene(pos - n * 0.22, w0, w1, w2, w3, w4));
      float thickness = clamp(dInner * 2.5 + 0.16, 0.12, 1.0);

      /* True 3D refraction + RGB chromatic dispersion */
      vec3 rDir = refract(rd, n, 1.0 / 1.45);
      vec3 gDir = refract(rd, n, 1.0 / 1.49);
      vec3 bDir = refract(rd, n, 1.0 / 1.54);
      vec3 reflDir = reflect(rd, n);

      if (dot(rDir, rDir) < 0.001) rDir = reflDir;
      if (dot(gDir, gDir) < 0.001) gDir = reflDir;
      if (dot(bDir, bDir) < 0.001) bDir = reflDir;

      /* Subtle exit-face re-convergence scaled by thickness */
      float exitMix = 0.24 * (1.0 - 0.55 * thickness);
      rDir = normalize(mix(rDir, rd, exitMix));
      gDir = normalize(mix(gDir, rd, exitMix));
      bDir = normalize(mix(bDir, rd, exitMix));

      float refrR = evalStudioEnv(rDir, screenUv, w2, w3, w4, 1.0).r;
      float refrG = evalStudioEnv(gDir, screenUv, w2, w3, w4, 1.0).g;
      float refrB = evalStudioEnv(bDir, screenUv, w2, w3, w4, 1.0).b;
      vec3 refrCol = vec3(refrR, refrG, refrB);

      /* Beer-Lambert internal borosilicate tint */
      vec3 obsAbsorb = exp(-thickness * vec3(0.46, 0.22, 0.07));
      vec3 bpAbsorb  = exp(-thickness * vec3(0.42, 0.22, 0.03));
      refrCol *= mix(obsAbsorb, bpAbsorb, u_themeMix);

      /* Subtle internal ambient crystal radiance */
      vec3 obsCyan = vec3(0.843, 0.933, 1.000);
      vec3 obsLav  = vec3(0.937, 0.820, 1.000);
      vec3 bpSapph = vec3(0.114, 0.306, 0.847);
      vec3 bpIndigo = vec3(0.396, 0.216, 0.918);

      vec3 glassBodyTint = mix(
        mix(obsCyan, obsLav, 0.35),
        mix(bpSapph, bpIndigo, 0.35),
        u_themeMix
      );
      refrCol += glassBodyTint * (1.0 - ndotv) * mix(0.12, 0.08, u_themeMix);

      /* Studio environment reflection + Fresnel edge tint */
      vec3 reflCol = evalStudioEnv(reflDir, screenUv, w2, w3, w4, 1.0);
      float iridPhase = atan(n.y, n.x + 0.00001) * 1.5 + u_time * 0.35;
      vec3 fresnelTint = mix(
        mix(obsCyan, obsLav, 0.5 + 0.5 * sin(iridPhase)),
        mix(bpSapph, bpIndigo, 0.5 + 0.5 * sin(iridPhase)),
        u_themeMix
      );

      vec3 edgeColor = mix(
        reflCol + fresnelTint * 0.48,
        mix(reflCol, fresnelTint * 0.65, 0.52),
        u_themeMix
      );
      vec3 glassCol = mix(
        refrCol,
        edgeColor,
        clamp(fresnel * 0.92, 0.04, 0.95)
      );

      /* Dual studio softbox specular highlights */
      vec3 keyLight = normalize(vec3(-0.46, 0.62, 0.64));
      vec3 fillLight = normalize(vec3(0.58, -0.34, 0.74));
      float specKey = pow(max(dot(reflDir, keyLight), 0.0001), 68.0);
      float specFill = pow(max(dot(reflDir, fillLight), 0.0001), 38.0);
      glassCol += mix(vec3(1.0), obsCyan, 0.25) * specKey * mix(0.85, 0.55, u_themeMix);
      glassCol += mix(obsLav, bpSapph, u_themeMix) * specFill * mix(0.38, 0.22, u_themeMix);

      /* Internal volumetric light packets for Scenes 2 & 3 */
      glassCol += evalInternalGlow(pos, w2, w3);

      /* Soften crystal opacity gently in Scene 4's peaceful clearing */
      col = mix(glassCol, bgCol, w4 * 0.42);
    } else if (w2 + w3 > 0.01) {
      /* Subtle exterior bloom around active optical boot flare & IPC pulses */
      float haloMask = exp(-max(minGlowDist, 0.0) * 8.5);
      col += evalInternalGlow(closestPos, w2, w3) * haloMask * 0.48;
    }
  }

  /* 1/255 film-grain dither to eliminate dark-void banding */
  float grain = (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
  gl_FragColor = vec4(clamp(col + grain, 0.0, 1.0), 1.0);
}
`;

/**
 * @brief Clamp a numeric value to `[min, max]`.
 * @param {number} value Input scalar.
 * @param {number} min Lower bound.
 * @param {number} max Upper bound.
 * @return {number} Clamped value.
 */
function clamp(value, min, max) {
  return Math.max(min, Math.min(max, value));
}

/**
 * @brief Linearly interpolate between two numbers.
 * @param {number} a Start value.
 * @param {number} b End value.
 * @param {number} t Interpolation factor.
 * @return {number} Interpolated value.
 */
function lerp(a, b, t) {
  return a + (b - a) * t;
}

/**
 * @brief Resolve whether Blueprint daylight theme is currently active.
 * @return {boolean} True when `data-theme="blueprint"`.
 */
function isBlueprintTheme() {
  return document.documentElement.dataset.theme === "blueprint";
}

/**
 * @brief Compile a WebGL shader of the given type.
 * @param {WebGLRenderingContext} gl Active WebGL context.
 * @param {number} type `gl.VERTEX_SHADER` or `gl.FRAGMENT_SHADER`.
 * @param {string} source GLSL source code.
 * @return {WebGLShader | null} Compiled shader or null on failure.
 */
function compileShader(gl, type, source) {
  const shader = gl.createShader(type);
  if (!shader) {
    return null;
  }
  gl.shaderSource(shader, source);
  gl.compileShader(shader);
  if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
    gl.deleteShader(shader);
    return null;
  }
  return shader;
}

/**
 * @brief Link vertex and fragment shaders into a WebGL program.
 * @param {WebGLRenderingContext} gl Active WebGL context.
 * @param {string} vertSrc Vertex shader GLSL source.
 * @param {string} fragSrc Fragment shader GLSL source.
 * @return {WebGLProgram | null} Linked program or null on failure.
 */
function createProgram(gl, vertSrc, fragSrc) {
  const vert = compileShader(gl, gl.VERTEX_SHADER, vertSrc);
  const frag = compileShader(gl, gl.FRAGMENT_SHADER, fragSrc);
  if (!vert || !frag) {
    if (vert) gl.deleteShader(vert);
    if (frag) gl.deleteShader(frag);
    return null;
  }

  const program = gl.createProgram();
  if (!program) {
    gl.deleteShader(vert);
    gl.deleteShader(frag);
    return null;
  }

  gl.attachShader(program, vert);
  gl.attachShader(program, frag);
  gl.linkProgram(program);
  gl.deleteShader(vert);
  gl.deleteShader(frag);

  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
    gl.deleteProgram(program);
    return null;
  }
  return program;
}

/**
 * @brief Paint a clean 2D studio-gradient & glass-orb fallback frame if WebGL fails.
 * @param {CanvasRenderingContext2D} ctx 2D rendering context.
 * @param {number} width Viewport CSS width.
 * @param {number} height Viewport CSS height.
 * @param {{
 *   progress: number,
 *   massRatio: number,
 *   bootProgress: number,
 * }} sim Current smoothed simulation state.
 * @param {{ x: number, y: number }} pointer Spring-damped pointer offset in `[-1, 1]`.
 * @param {{ x: number, y: number, age: number }} ripple Active ripple state.
 * @param {boolean} bp Whether Blueprint daylight theme is active.
 */
function drawFallbackScene(ctx, width, height, sim, pointer, ripple, bp) {
  const bg = ctx.createRadialGradient(
    width * 0.5,
    height * 0.42,
    width * 0.04,
    width * 0.5,
    height * 0.5,
    Math.max(width, height) * 0.78,
  );
  if (bp) {
    bg.addColorStop(0, "#f7f8f5");
    bg.addColorStop(0.6, "#f1f3ef");
    bg.addColorStop(1, "#e7eaf0");
  } else {
    bg.addColorStop(0, "#0d162c");
    bg.addColorStop(0.55, "#070b15");
    bg.addColorStop(1, "#04060b");
  }
  ctx.fillStyle = bg;
  ctx.fillRect(0, 0, width, height);

  const minDim = Math.min(width, height);
  const w0 = clamp(1 - sim.progress, 0, 1);
  const w1 = clamp(1 - Math.abs(sim.progress - 1), 0, 1);
  const w2 = clamp(1 - Math.abs(sim.progress - 2), 0, 1);
  const w4 = clamp(sim.progress - 3, 0, 1);

  const cx = width * 0.5 + pointer.x * width * 0.03;
  const cy = height * 0.5 + pointer.y * height * 0.03;
  const orbR =
    minDim * (0.21 * w0 + lerp(0.11, 0.22, sim.massRatio) * w1 + 0.06 * w2) *
    (1 - 0.65 * w4);

  if (orbR > 4) {
    const glass = ctx.createRadialGradient(
      cx - orbR * 0.3,
      cy - orbR * 0.3,
      orbR * 0.08,
      cx,
      cy,
      orbR,
    );
    glass.addColorStop(
      0,
      bp ? "rgba(255, 255, 255, 0.55)" : "rgba(215, 238, 255, 0.24)",
    );
    glass.addColorStop(
      0.72,
      bp ? "rgba(29, 78, 216, 0.14)" : "rgba(239, 209, 255, 0.11)",
    );
    glass.addColorStop(1, "rgba(0, 0, 0, 0)");
    ctx.fillStyle = glass;
    ctx.beginPath();
    ctx.arc(cx, cy, orbR, 0, Math.PI * 2);
    ctx.fill();

    ctx.strokeStyle = bp
      ? "rgba(29, 78, 216, 0.24)"
      : "rgba(215, 238, 255, 0.28)";
    ctx.lineWidth = 1.25;
    ctx.stroke();
  }

  if (w2 > 0.05) {
    const flareX = lerp(0.16, 0.84, sim.bootProgress) * width;
    ctx.strokeStyle = bp
      ? `rgba(29, 78, 216, ${(0.28 * w2).toFixed(3)})`
      : `rgba(215, 238, 255, ${(0.34 * w2).toFixed(3)})`;
    ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.moveTo(0, height * 0.5);
    ctx.lineTo(width, height * 0.5);
    ctx.stroke();

    ctx.fillStyle = bp
      ? `rgba(101, 55, 234, ${(0.32 * w2).toFixed(3)})`
      : `rgba(239, 209, 255, ${(0.42 * w2).toFixed(3)})`;
    ctx.beginPath();
    ctx.arc(flareX, height * 0.5, 22, 0, Math.PI * 2);
    ctx.fill();
  }

  if (ripple.age > 0) {
    const rr = ripple.age * minDim * 0.72;
    const alpha = Math.max(0, 1 - ripple.age / 1.8) * 0.32;
    ctx.strokeStyle = bp
      ? `rgba(29, 78, 216, ${alpha.toFixed(3)})`
      : `rgba(215, 238, 255, ${alpha.toFixed(3)})`;
    ctx.lineWidth = 1.5;
    ctx.beginPath();
    ctx.arc(ripple.x * width, ripple.y * height, rr, 0, Math.PI * 2);
    ctx.stroke();
  }
}

/**
 * @brief Initialize the 3D raymarched optical physics engine on a `<canvas>`.
 *
 * @param {HTMLCanvasElement | null} canvasEl Target canvas element.
 * @param {{
 *   sceneProgress?: number,
 *   massRatio?: number,
 *   bootProgress?: number,
 * }} [options] Optional initial simulation state.
 * @return {{
 *   setSceneProgress: (progress: number) => void,
 *   setMassRatio: (ratio: number) => void,
 *   setBootProgress: (progress: number) => void,
 *   triggerRipple: (nx: number, ny: number, strength?: number) => void,
 *   spawnFlowPulse: (nx: number, ny: number) => void,
 *   destroy: () => void,
 * }} Optical physics controller.
 */
export function initPhysicsCore(canvasEl, options = {}) {
  const noopApi = {
    setSceneProgress: () => {},
    setMassRatio: () => {},
    setBootProgress: () => {},
    triggerRipple: () => {},
    spawnFlowPulse: () => {},
    destroy: () => {},
  };

  if (!canvasEl || typeof canvasEl.getContext !== "function") {
    return noopApi;
  }

  const glOpts = {
    alpha: false,
    antialias: false,
    depth: false,
    stencil: false,
    preserveDrawingBuffer: false,
    powerPreference: "high-performance",
  };

  const gl =
    canvasEl.getContext("webgl", glOpts) ||
    canvasEl.getContext("experimental-webgl", glOpts);
  const fallbackCtx = gl ? null : canvasEl.getContext("2d", { alpha: false });

  if (!gl && !fallbackCtx) {
    return noopApi;
  }

  const motionQuery = window.matchMedia("(prefers-reduced-motion: reduce)");
  let reducedMotion = motionQuery.matches;

  let width = 0;
  let height = 0;
  let dpr = 1;
  let rafId = 0;
  let destroyed = false;
  let isVisible = true;
  let contextLost = false;
  let lastTime = 0;
  let elapsed = 0;
  let ambientPulseTimer = 0;

  /* Target & smoothed uniform state */
  const sim = {
    targetProgress: clamp(Number(options.sceneProgress) || 0, 0, 4),
    progress: clamp(Number(options.sceneProgress) || 0, 0, 4),
    targetMassRatio: clamp(
      options.massRatio !== undefined ? Number(options.massRatio) : 1,
      0,
      1,
    ),
    massRatio: clamp(
      options.massRatio !== undefined ? Number(options.massRatio) : 1,
      0,
      1,
    ),
    targetBootProgress: clamp(Number(options.bootProgress) || 0, 0, 1),
    bootProgress: clamp(Number(options.bootProgress) || 0, 0, 1),
    targetThemeMix: isBlueprintTheme() ? 1 : 0,
    themeMix: isBlueprintTheme() ? 1 : 0,
  };

  /* Spring-damped 3D camera parallax & magnetic surface pull (`[-1, 1]`) */
  const pointer = {
    targetX: 0,
    targetY: 0,
    x: 0,
    y: 0,
    vx: 0,
    vy: 0,
    active: false,
  };

  const ripple = { x: 0.5, y: 0.5, age: 0, strength: 0 };

  const pulses = Array.from({ length: MAX_PULSES }, () => ({
    x: -0.2,
    y: 0.5,
    age: 0,
    speed: 0.36,
  }));
  const pulseFlat = new Float32Array(MAX_PULSES * 4);
  let nextPulseSlot = 0;

  let glState = null;

  const initGlResources = () => {
    if (!gl) {
      return false;
    }
    const program = createProgram(gl, VERTEX_SHADER_SRC, FRAGMENT_SHADER_SRC);
    if (!program) {
      return false;
    }

    const buffer = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
    gl.bufferData(
      gl.ARRAY_BUFFER,
      new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]),
      gl.STATIC_DRAW,
    );

    const aPos = gl.getAttribLocation(program, "a_pos");
    gl.enableVertexAttribArray(aPos);
    gl.vertexAttribPointer(aPos, 2, gl.FLOAT, false, 0, 0);

    glState = {
      program,
      buffer,
      uTime: gl.getUniformLocation(program, "u_time"),
      uAspect: gl.getUniformLocation(program, "u_aspect"),
      uProgress: gl.getUniformLocation(program, "u_progress"),
      uMassRatio: gl.getUniformLocation(program, "u_massRatio"),
      uBootProgress: gl.getUniformLocation(program, "u_bootProgress"),
      uThemeMix: gl.getUniformLocation(program, "u_themeMix"),
      uPointer: gl.getUniformLocation(program, "u_pointer"),
      uRipple: gl.getUniformLocation(program, "u_ripple"),
      uPulses:
        gl.getUniformLocation(program, "u_pulses[0]") ||
        gl.getUniformLocation(program, "u_pulses"),
    };

    return true;
  };

  if (gl && !initGlResources()) {
    return noopApi;
  }

  /** @brief Resize canvas buffer with DPR capped at `<= 1.5` for 60fps raymarching. */
  const updateSize = () => {
    const rect = canvasEl.getBoundingClientRect();
    const nextW = Math.max(0, Math.round(rect.width));
    const nextH = Math.max(0, Math.round(rect.height));
    const nextDpr = Math.min(window.devicePixelRatio || 1, 1.5);

    if (nextW === width && nextH === height && nextDpr === dpr) {
      return;
    }

    width = nextW;
    height = nextH;
    dpr = nextDpr;

    canvasEl.width = Math.max(1, Math.round(width * dpr));
    canvasEl.height = Math.max(1, Math.round(height * dpr));

    if (gl) {
      gl.viewport(0, 0, canvasEl.width, canvasEl.height);
    } else if (fallbackCtx) {
      fallbackCtx.setTransform(dpr, 0, 0, dpr, 0, 0);
    }
  };

  /** @brief Activate an IPC flow pulse slot in Scene 3's waveguide. */
  const pushPulse = (nx, ny) => {
    const slot = pulses[nextPulseSlot];
    nextPulseSlot = (nextPulseSlot + 1) % MAX_PULSES;
    slot.x = clamp(nx, -0.08, 1.05);
    slot.y = clamp(ny, 0.34, 0.66);
    slot.age = 0.001;
    slot.speed = 0.34 + (nextPulseSlot % 3) * 0.06;
  };

  /** @brief Advance spring-damped parallax, uniforms, ripples, and waveguide packets. */
  const stepSimulation = (dt) => {
    elapsed += dt;

    const smoothRate = 1 - Math.exp(-dt * 6.5);
    sim.progress = lerp(sim.progress, sim.targetProgress, smoothRate);
    sim.massRatio = lerp(sim.massRatio, sim.targetMassRatio, smoothRate);
    sim.bootProgress = lerp(sim.bootProgress, sim.targetBootProgress, smoothRate);
    sim.themeMix = lerp(sim.themeMix, sim.targetThemeMix, 1 - Math.exp(-dt * 8));

    if (!pointer.active) {
      pointer.targetX = 0;
      pointer.targetY = 0;
    }

    /* Critically-damped spring for smooth 3D camera parallax */
    const stiffness = 56;
    const damping = 14.5;
    const ax = (pointer.targetX - pointer.x) * stiffness - pointer.vx * damping;
    const ay = (pointer.targetY - pointer.y) * stiffness - pointer.vy * damping;
    pointer.vx += ax * dt;
    pointer.vy += ay * dt;
    pointer.x += pointer.vx * dt;
    pointer.y += pointer.vy * dt;

    if (ripple.age > 0) {
      ripple.age += dt;
      if (ripple.age >= 1.8) {
        ripple.age = 0;
      }
    }

    let activeCount = 0;
    for (let i = 0; i < MAX_PULSES; i += 1) {
      const p = pulses[i];
      if (p.age > 0) {
        p.x += p.speed * dt;
        p.y = lerp(p.y, 0.5, 1 - Math.exp(-dt * 2.8));
        p.age += dt;
        if (p.x > 1.24 || p.age > 4.4) {
          p.age = 0;
        } else {
          activeCount += 1;
        }
      }
    }

    const scene3Weight = 1 - Math.min(1, Math.abs(sim.progress - 3));
    if (scene3Weight > 0.35 && activeCount < 2) {
      ambientPulseTimer += dt;
      if (ambientPulseTimer > 1.45) {
        ambientPulseTimer = 0;
        pushPulse(-0.04, 0.5);
      }
    } else {
      ambientPulseTimer = 0;
    }
  };

  /** @brief Upload uniforms and render the 3D raymarched optical pass (or 2D fallback). */
  const renderFrame = () => {
    if (width < 2 || height < 2) {
      return;
    }

    if (!gl || !glState) {
      if (fallbackCtx) {
        drawFallbackScene(
          fallbackCtx,
          width,
          height,
          sim,
          pointer,
          ripple,
          isBlueprintTheme(),
        );
      }
      return;
    }

    if (contextLost) {
      return;
    }

    for (let i = 0; i < MAX_PULSES; i += 1) {
      const p = pulses[i];
      const base = i * 4;
      pulseFlat[base] = p.x;
      pulseFlat[base + 1] = p.y;
      pulseFlat[base + 2] = p.age;
      pulseFlat[base + 3] = p.speed;
    }

    gl.useProgram(glState.program);
    gl.uniform1f(glState.uTime, reducedMotion ? 0 : elapsed);
    gl.uniform1f(glState.uAspect, width / Math.max(1, height));
    gl.uniform1f(glState.uProgress, sim.progress);
    gl.uniform1f(glState.uMassRatio, sim.massRatio);
    gl.uniform1f(glState.uBootProgress, sim.bootProgress);
    gl.uniform1f(glState.uThemeMix, sim.themeMix);
    gl.uniform2f(glState.uPointer, pointer.x, pointer.y);
    gl.uniform4f(
      glState.uRipple,
      ripple.x,
      ripple.y,
      ripple.age,
      ripple.strength,
    );
    gl.uniform4fv(glState.uPulses, pulseFlat);

    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
  };

  /** @brief Main animation frame loop gated by visibility and reduced-motion. */
  const tick = (timestamp) => {
    if (destroyed || !isVisible || document.hidden || reducedMotion || contextLost) {
      rafId = 0;
      return;
    }

    if (!lastTime) {
      lastTime = timestamp;
    }
    const dt = Math.min(0.05, Math.max(0.001, (timestamp - lastTime) * 0.001));
    lastTime = timestamp;

    stepSimulation(dt);
    renderFrame();
    rafId = window.requestAnimationFrame(tick);
  };

  const startLoop = () => {
    if (
      destroyed ||
      reducedMotion ||
      !isVisible ||
      document.hidden ||
      contextLost ||
      rafId
    ) {
      return;
    }
    lastTime = 0;
    rafId = window.requestAnimationFrame(tick);
  };

  const stopLoop = () => {
    if (rafId) {
      window.cancelAnimationFrame(rafId);
      rafId = 0;
    }
  };

  const snapReducedMotion = () => {
    sim.progress = sim.targetProgress;
    sim.massRatio = sim.targetMassRatio;
    sim.bootProgress = sim.targetBootProgress;
    sim.themeMix = sim.targetThemeMix;
    renderFrame();
  };

  const handlePointerMove = (event) => {
    const rect = canvasEl.getBoundingClientRect();
    if (rect.width <= 0 || rect.height <= 0) {
      return;
    }
    const nx = clamp((event.clientX - rect.left) / rect.width, 0, 1);
    const ny = clamp((event.clientY - rect.top) / rect.height, 0, 1);
    pointer.targetX = (nx - 0.5) * 2;
    pointer.targetY = (ny - 0.5) * 2;
    pointer.active = true;
  };

  const handlePointerLeave = () => {
    pointer.active = false;
  };

  const handleThemeChange = () => {
    sim.targetThemeMix = isBlueprintTheme() ? 1 : 0;
    if (reducedMotion || !rafId) {
      sim.themeMix = sim.targetThemeMix;
      renderFrame();
    }
  };

  const handleVisibilityChange = () => {
    if (document.hidden) {
      stopLoop();
    } else {
      startLoop();
    }
  };

  const handleMotionChange = (event) => {
    reducedMotion = event.matches;
    if (reducedMotion) {
      stopLoop();
      snapReducedMotion();
    } else {
      startLoop();
    }
  };

  const handleContextLost = (event) => {
    event.preventDefault();
    contextLost = true;
    stopLoop();
  };

  const handleContextRestored = () => {
    contextLost = false;
    initGlResources();
    updateSize();
    renderFrame();
    startLoop();
  };

  let resizeObserver = null;
  if (typeof ResizeObserver === "function") {
    resizeObserver = new ResizeObserver(() => {
      updateSize();
      if (reducedMotion || !rafId) {
        renderFrame();
      }
    });
    resizeObserver.observe(canvasEl);
  } else {
    window.addEventListener("resize", updateSize);
  }

  let intersectionObserver = null;
  if (typeof IntersectionObserver === "function") {
    intersectionObserver = new IntersectionObserver(
      (entries) => {
        const entry = entries[0];
        isVisible = Boolean(entry && entry.isIntersecting);
        if (isVisible) {
          startLoop();
        } else {
          stopLoop();
        }
      },
      { threshold: 0.02 },
    );
    intersectionObserver.observe(canvasEl);
  }

  window.addEventListener("pointermove", handlePointerMove, { passive: true });
  window.addEventListener("pointerleave", handlePointerLeave, { passive: true });
  window.addEventListener("koko:themechange", handleThemeChange);
  document.addEventListener("visibilitychange", handleVisibilityChange);
  canvasEl.addEventListener("webglcontextlost", handleContextLost);
  canvasEl.addEventListener("webglcontextrestored", handleContextRestored);

  if (typeof motionQuery.addEventListener === "function") {
    motionQuery.addEventListener("change", handleMotionChange);
  }

  updateSize();
  renderFrame();
  startLoop();

  return {
    /**
     * @brief Set continuous scene progress (`0.0 -> 4.0`).
     * @param {number} progress Continuous scroll progress across scenes 0..4.
     */
    setSceneProgress(progress) {
      if (Number.isFinite(progress)) {
        sim.targetProgress = clamp(progress, 0, 4);
        if (reducedMotion) {
          snapReducedMotion();
        }
      }
    },

    /**
     * @brief Set Scene 1 weight-shedding mass ratio (`0.0` pure crystal -> `1.0` heavy mass).
     * @param {number} ratio Normalized mass ratio in `[0, 1]`.
     */
    setMassRatio(ratio) {
      if (Number.isFinite(ratio)) {
        sim.targetMassRatio = clamp(ratio, 0, 1);
        if (reducedMotion) {
          snapReducedMotion();
        }
      }
    },

    /**
     * @brief Set Scene 2 optical boot horizon progress (`0.0 -> 1.0`).
     * @param {number} progress Normalized boot progress in `[0, 1]`.
     */
    setBootProgress(progress) {
      if (Number.isFinite(progress)) {
        sim.targetBootProgress = clamp(progress, 0, 1);
        if (reducedMotion) {
          snapReducedMotion();
        }
      }
    },

    /**
     * @brief Trigger an expanding optical wave ripple at normalized screen coordinates.
     * @param {number} nx Normalized X coordinate (`0..1`).
     * @param {number} ny Normalized Y coordinate (`0..1`).
     * @param {number} [strength=1.0] Ripple amplitude scalar.
     */
    triggerRipple(nx, ny, strength = 1.0) {
      if (!Number.isFinite(nx) || !Number.isFinite(ny)) {
        return;
      }
      ripple.x = clamp(nx, 0, 1);
      ripple.y = clamp(ny, 0, 1);
      ripple.age = 0.001;
      ripple.strength = Number.isFinite(strength) ? clamp(strength, 0, 2.5) : 1.0;
      if (reducedMotion) {
        renderFrame();
      }
    },

    /**
     * @brief Spawn an optical IPC flow pulse inside Scene 3's laminar glass waveguide.
     * @param {number} nx Normalized X spawn coordinate (`0..1`).
     * @param {number} ny Normalized Y spawn coordinate (`0..1`).
     */
    spawnFlowPulse(nx, ny) {
      const safeX = Number.isFinite(nx) ? nx : 0.1;
      const safeY = Number.isFinite(ny) ? ny : 0.5;
      pushPulse(safeX, safeY);
      if (reducedMotion) {
        renderFrame();
      }
    },

    /**
     * @brief Tear down RAF loop, observers, listeners, and WebGL resources.
     */
    destroy() {
      if (destroyed) {
        return;
      }
      destroyed = true;
      stopLoop();

      if (resizeObserver) {
        resizeObserver.disconnect();
      } else {
        window.removeEventListener("resize", updateSize);
      }
      if (intersectionObserver) {
        intersectionObserver.disconnect();
      }

      window.removeEventListener("pointermove", handlePointerMove);
      window.removeEventListener("pointerleave", handlePointerLeave);
      window.removeEventListener("koko:themechange", handleThemeChange);
      document.removeEventListener("visibilitychange", handleVisibilityChange);
      canvasEl.removeEventListener("webglcontextlost", handleContextLost);
      canvasEl.removeEventListener("webglcontextrestored", handleContextRestored);
      if (typeof motionQuery.removeEventListener === "function") {
        motionQuery.removeEventListener("change", handleMotionChange);
      }

      if (gl && glState) {
        gl.deleteBuffer(glState.buffer);
        gl.deleteProgram(glState.program);
        glState = null;
      }
    },
  };
}
