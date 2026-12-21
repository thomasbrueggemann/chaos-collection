// GLSL for the toon renderer. One scene shader (all lit modes, materials, shadows, lamps), one depth-only
// mode for the shadow pass, a post chain (bright pass, blur, composite with SSAO, grade, tonemap).
#include "render/shaders.hpp"

namespace cc {

// What every scene program needs to know about this view: one buffer, filled once per view. uMode (see Mode in gfx.hpp; 10/11 outline
// toon/soft, 20 shadow depth) is a constant of each program, and only the FADE programs may throw pixels away: an Apple graphics card
// skips hidden surfaces only as long as a shader has no `discard`, and most of the picture is hidden surfaces.
const char* kSceneHead = R"GLSL(
layout(std140) uniform Frame {
  mat4 mvp;                 // view * projection (model is per instance); light view-projection in the shadow pass
  mat4 uLightVP;
  vec4 uFS[8];              // whole-object fade volumes (trees and bushes between the camera and the player)
  vec4 uLP[12];
  vec4 uLC[12];
  vec4 F[11];
};
#define uSunDir F[0].xyz
#define uTime F[0].w
#define uSunCol F[1].xyz
#define uRim F[1].w
#define uAmbSky F[2].xyz
#define uWet F[2].w
#define uAmbGround F[3].xyz
#define uGlowK F[3].w
#define uFogCol F[4].xyz
#define uShadowOn F[4].w
#define uCam F[5].xyz
#define uShadowSoft F[5].w
#define uRimCol F[6].xyz
#define uFadeR F[6].w
#define uTint F[7].xyz
#define uOutlinePx F[7].w
#define uFocus F[8].xyz
#define uNL int(F[8].w)
#define uFogRange F[9].xy
#define uViewport F[9].zw
#define uWind F[10].xy
#define uNFS int(F[10].z)
)GLSL";

const char* kSceneVs = R"GLSL(
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform samplerBuffer uInst;    // all instance matrices of this view: 4 RGBA32F texels per instance
uniform int uBase;
uniform int uRB;            // 1 while drawing the shared rounded-box mesh (bevel radius packed in extra)
out vec3 vN;
out vec3 vW;
out vec3 vCol;
out float vExtra;
out vec2 vUV;
out vec4 vVC;
out vec3 vLocal;
out vec3 vNL;
out float vDepth;
void main() {
  int iid = uBase + gl_InstanceID;
  int ip = iid * 4;
  mat4 M = mat4(texelFetch(uInst, ip), texelFetch(uInst, ip + 1), texelFetch(uInst, ip + 2), texelFetch(uInst, ip + 3));
  vCol = vec3(M[0].w, M[1].w, M[2].w);
  float ex = M[3].w;
  float bev = 0.0;
  if (uRB == 1) { bev = floor(ex / 64.0 + 0.001); ex -= bev * 64.0; }
  vExtra = ex;
  M[0].w = 0.0; M[1].w = 0.0; M[2].w = 0.0; M[3].w = 1.0;
  vec3 a = M[0].xyz, b = M[1].xyz, c = M[2].xyz;
  vec3 sc2 = max(vec3(dot(a, a), dot(b, b), dot(c, c)), vec3(1e-6));
  mat3 B = mat3(a, b, c);
  vec4 wp = M * vec4(vertexPosition, 1.0);
  vec3 vpos = vertexPosition;
  vec3 vnrm = vertexNormal;
  if (uRB == 1) {
    vec3 S = sqrt(sc2);
    float r = min(bev * 0.01, 0.5 * min(S.x, min(S.y, S.z)));
    vec3 sg = sign(vertexPosition);
    vec3 off = vertexPosition - sg * 0.25;
    vec3 lp = sg * (S * 0.5 - r) + off * (r * 4.0);
    mat3 R = mat3(a / S.x, b / S.y, c / S.z);
    wp = vec4(M[3].xyz + R * lp, 1.0);
    vpos = lp / S;
  }
#if uMode == 20
  gl_Position = mvp * wp;     // depth only: nothing else is looked at
#else
  if (uMode == 12) {         // wind in grass tufts: bend grows with height above the root
    float h = vertexPosition.y;
    float ph = dot(M[3].xz, vec2(0.71, 0.93)) + uTime * 2.3;
    vec2 w = (vec2(sin(ph), cos(ph * 0.83)) * 0.45 + uWind * 0.55) * h * h * 0.42;
    wp.xz += w;
  }
  vec3 hull = vertexColor.rgb * 2.0 - 1.0;
  vN = normalize(B * (vnrm / sc2));
  if (uRB == 1) { mat3 R2 = mat3(a / sqrt(sc2.x), b / sqrt(sc2.y), c / sqrt(sc2.z)); vN = normalize(R2 * vertexNormal); }
  vW = wp.xyz;
  vUV = vertexTexCoord;
  vVC = vertexColor;
  vLocal = vpos * sqrt(sc2);
  vNL = vertexNormal;
  vec4 clip = mvp * wp;
  vDepth = clip.w;
  if (uMode == 12) vVC.a = vertexPosition.y;
  if (uMode == 10 || uMode == 11) {
    vec3 hw = normalize(B * (hull / sc2));
    if (uRB == 1) { mat3 R3 = mat3(a / sqrt(sc2.x), b / sqrt(sc2.y), c / sqrt(sc2.z)); hw = normalize(R3 * hull); }
    vec4 hc = mvp * vec4(hw, 0.0);
    vec2 d = hc.xy;
    float l = length(d);
    d = l > 1e-5 ? d / l : vec2(0.0);
    float px = uOutlinePx * clamp(26.0 / max(clip.w, 0.5), 0.42, 1.3);   // thinner with distance, never fat up close
    clip.xy += d * (px * 2.0 / uViewport) * clip.w;
    clip.z += 0.0008 * clip.w;
  }
  gl_Position = clip;
#endif
}
)GLSL";

const char* kSceneFs = R"GLSL(
#if uMode == 20
void main() {}
#else
in vec3 vN;
in vec3 vW;
in vec3 vCol;
in float vExtra;
in vec2 vUV;
in vec4 vVC;
in vec3 vLocal;
in vec3 vNL;
in float vDepth;
uniform sampler2DShadow uShadow;
out vec4 fragColor;

// ---------------------------------------------------------------- noise
float h21(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float h31(vec3 p) { p = fract(p * vec3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return fract((p.x + p.y) * p.z); }
float vn2(vec2 p) {
  vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(h21(i), h21(i + vec2(1, 0)), f.x), mix(h21(i + vec2(0, 1)), h21(i + vec2(1, 1)), f.x), f.y);
}
float vn3(vec3 p) {
  vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  float a = mix(mix(h31(i), h31(i + vec3(1, 0, 0)), f.x), mix(h31(i + vec3(0, 1, 0)), h31(i + vec3(1, 1, 0)), f.x), f.y);
  float b = mix(mix(h31(i + vec3(0, 0, 1)), h31(i + vec3(1, 0, 1)), f.x), mix(h31(i + vec3(0, 1, 1)), h31(i + vec3(1, 1, 1)), f.x), f.y);
  return mix(a, b, f.z);
}
float fbm2(vec2 p) { return vn2(p) * 0.5 + vn2(p * 2.03) * 0.25 + vn2(p * 4.1) * 0.125 + vn2(p * 8.3) * 0.0625; }
float fbm2c(vec2 p) { return vn2(p) * 0.62 + vn2(p * 2.03) * 0.38; }   // two-octave version for broad, low-frequency tone (the ground is most of the screen)
// cellular distance: x = nearest, y = second nearest
vec2 cell(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  float d1 = 9.0, d2 = 9.0;
  for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
    vec2 g = vec2(x, y);
    vec2 o = vec2(h21(i + g), h21(i + g + 17.3));
    float d = length(g + o - f);
    if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
  }
  return vec2(d1, d2);
}
// dithered see-through for anything between the camera and the player (trees, the truck, fences)
float fadeVis() {
  float whole = 1.0;
  for (int i = 0; i < 8; i++) { if (i >= uNFS) break; if (distance(vW, uFS[i].xyz) < uFS[i].w) whole = 0.14; }
  if (uFadeR <= 0.0) return whole;
  vec3 ab = uFocus - uCam;
  float L = length(ab);
  vec3 dir = ab / max(L, 0.001);
  vec3 q = vW - uCam;
  float t = dot(q, dir);
  float d = length(q - dir * t);
  float front = smoothstep(L - 0.7, L - 2.0, t) * step(0.8, t);
  float near = 1.0 - smoothstep(uFadeR * 0.55, uFadeR, d);
  return min(whole, 1.0 - near * front * 0.9);
}
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }

vec3 fogIt(vec3 c) {
  float d = length(vW - uCam);
  float f = clamp((d - uFogRange.x) / max(uFogRange.y - uFogRange.x, 1.0), 0.0, 1.0);
  f = f * f * (3.0 - 2.0 * f);
  return mix(c, uFogCol, f * 0.92);
}

const vec2 PD[12] = vec2[12](vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696, 0.457), vec2(-0.203, 0.621),
  vec2(0.962, -0.195), vec2(0.473, -0.480), vec2(0.519, 0.767), vec2(0.185, -0.893), vec2(0.507, 0.064), vec2(0.896, 0.412),
  vec2(-0.322, -0.933), vec2(-0.792, -0.598));

float shadowAt(vec3 wp, vec3 N) {
  if (uShadowOn < 0.5) return 1.0;
  vec4 lp = uLightVP * vec4(wp + N * 0.07, 1.0);
  vec3 p = lp.xyz / lp.w * 0.5 + 0.5;
  float edge = max(abs(lp.x), abs(lp.y));
  if (edge > 1.0 || p.z > 1.0) return 1.0;
  float rot = 6.2831853 * ign(gl_FragCoord.xy);
  float cs = cos(rot), sn = sin(rot);
  mat2 R = mat2(cs, -sn, sn, cs);
  float s = 0.0;
  for (int i = 0; i < 12; i++) s += texture(uShadow, vec3(p.xy + R * PD[i] * uShadowSoft, p.z - 0.00035));
  s /= 12.0;
  return mix(s, 1.0, smoothstep(0.82, 1.0, edge));
}

// ---------------------------------------------------------------- materials
// mat ids ride in the instance's extra slot: extra = flash + 4 * mat
struct Surf { vec3 albedo; float gloss; float metal; float rough; };

Surf material(int mat, vec3 albedo, vec3 lp, vec3 N) {
  Surf s; s.albedo = albedo; s.gloss = 0.0; s.metal = 0.0; s.rough = 0.0;
  if (mat == 1) {                                  // roof tiles
    if (N.y > 0.8) {                               // slab top: rows run along the ridge (x), stepping down the slope (z)
      float rowH = 0.3;
      float row = floor(lp.z / rowH);
      float u = lp.x / 0.4 + 0.5 * mod(row, 2.0);
      float col = floor(u);
      float ru = fract(u), rv = fract(lp.z / rowH);
      float tone = 0.88 + 0.24 * h21(vec2(row, col));
      float edge = smoothstep(0.0, 0.22, rv) * smoothstep(0.0, 0.06, ru) * smoothstep(0.0, 0.06, 1.0 - ru);
      s.albedo *= tone * mix(0.6, 1.0, edge);
      s.gloss = 0.12;
      return s;
    }
    if (abs(N.z) > 0.75) { float l = fract(lp.y / 0.2); s.albedo *= 0.88 + 0.12 * smoothstep(0.0, 0.1, l); return s; }
    float rowH = 0.24;
    float row = floor(lp.y / rowH);
    float u = lp.z / 0.42 + 0.5 * mod(row, 2.0);
    float col = floor(u);
    float ru = fract(u), rv = fract(lp.y / rowH);
    float tone = 0.9 + 0.2 * h21(vec2(row, col));
    float edge = smoothstep(0.0, 0.16, rv) * smoothstep(0.0, 0.05, ru) * smoothstep(0.0, 0.05, 1.0 - ru);
    s.albedo *= tone * mix(0.62, 1.0, edge);
    s.albedo *= 0.94 + 0.12 * vn2(lp.xz * 1.7);
    s.gloss = 0.15;
  } else if (mat == 2) {                           // clapboard siding
    float hz = abs(N.x) > 0.5 ? lp.z : lp.x;
    float l = fract(lp.y / 0.2);
    s.albedo *= mix(0.78, 1.04, smoothstep(0.0, 0.18, l)) * (0.97 + 0.06 * h21(vec2(floor(lp.y / 0.2), 3.0)));
    s.albedo *= 0.97 + 0.06 * vn2(vec2(hz * 0.8, lp.y * 4.0));
  } else if (mat == 3) {                           // brick
    float hz = abs(N.x) > 0.5 ? lp.z : lp.x;
    float rowH = 0.13, bw = 0.34;
    float row = floor(lp.y / rowH);
    float u = hz / bw + 0.5 * mod(row, 2.0);
    vec2 f = vec2(fract(u), fract(lp.y / rowH));
    float mortar = 1.0 - smoothstep(0.0, 0.08, min(min(f.x, 1.0 - f.x) * 0.5, min(f.y, 1.0 - f.y) * 0.35));
    float tone = 0.86 + 0.28 * h21(vec2(floor(u), row));
    s.albedo = mix(s.albedo * tone, vec3(0.78, 0.74, 0.68), clamp(mortar, 0.0, 1.0) * 0.8);
  } else if (mat == 4) {                           // wood planks
    float hz = abs(N.x) > 0.5 ? lp.z : lp.x;
    float u = hz / 0.18;
    float pl = floor(u);
    float f = fract(u);
    float grain = vn2(vec2(lp.y * 1.6 + pl * 7.0, hz * 22.0)) * 0.12;
    s.albedo *= (0.9 + 0.18 * h21(vec2(pl, 1.0))) * (1.0 - grain) * mix(0.7, 1.0, smoothstep(0.0, 0.08, f) * smoothstep(0.0, 0.08, 1.0 - f));
  } else if (mat == 5) {                           // concrete / driveway
    float n = vn2(lp.xz * 9.0) * 0.5 + vn2(lp.xz * 28.0) * 0.5;
    s.albedo *= 0.9 + 0.16 * n;
    float j = min(abs(fract(lp.x / 2.4 + 0.5) - 0.5), abs(fract(lp.z / 2.4 + 0.5) - 0.5));
    s.albedo *= mix(0.72, 1.0, smoothstep(0.0, 0.012, j));
  } else if (mat == 6) {                           // glossy vinyl paint
    s.gloss = 1.0;
    s.albedo *= 0.97 + 0.05 * vn3(lp * 7.0);
  } else if (mat == 7) {                           // glass
    s.gloss = 1.3;
    float streak = smoothstep(0.05, 0.0, abs(fract((lp.x + lp.y * 0.8) * 0.9) - 0.3) - 0.07);
    s.albedo = mix(s.albedo, vec3(0.8, 0.92, 1.0), streak * 0.25);
    s.rough = 0.5;
  } else if (mat == 8) {                           // tyre tread / sidewall
    float ang = atan(lp.z, lp.x);
    if (abs(N.y) < 0.5) {
      float u = ang * 3.8197;
      float zig = step(0.5, fract(lp.y * 1.5)) * 0.5;
      vec2 f = vec2(fract(u + zig), fract(lp.y * 3.0 + 0.5));
      float groove = smoothstep(0.0, 0.1, f.x) * smoothstep(0.0, 0.1, 1.0 - f.x) * smoothstep(0.0, 0.07, f.y) * smoothstep(0.0, 0.07, 1.0 - f.y);
      s.albedo *= mix(0.45, 1.05, groove);
    } else {
      float r = length(lp.xz);
      s.albedo *= 0.8 + 0.25 * smoothstep(0.0, 0.02, abs(fract(r * 7.0) - 0.5) - 0.3);
    }
  } else if (mat == 9) {                           // rust / grime
    float n = fbm2(lp.xz * 3.1 + lp.y * 2.3);
    float n2 = vn3(lp * 5.0);
    float rust = smoothstep(0.58, 0.82, n * 0.7 + n2 * 0.5);
    s.albedo = mix(s.albedo, vec3(0.45, 0.2, 0.08), rust * 0.75);
    s.albedo *= 1.0 - 0.18 * smoothstep(0.45, 0.2, n);
  } else if (mat == 10) {                          // metal
    s.gloss = 0.8; s.metal = 1.0;
    s.albedo *= 0.92 + 0.12 * vn2(vec2(lp.y * 40.0, lp.x * 3.0 + lp.z * 3.0));
  } else if (mat == 11) {                          // leafy foliage
    float n = vn3(vW * 2.1) * 0.55 + vn3(vW * 5.3) * 0.45;
    s.albedo *= 0.8 + 0.4 * n;
    s.gloss = 0.0;
  } else if (mat == 12) {                          // plaster / stucco
    s.albedo *= 0.94 + 0.1 * vn2(lp.xy * 6.0 + lp.zx * 4.0);
  } else if (mat == 13) {                          // asphalt on props (driveways, cars' roads)
    s.albedo *= 0.88 + 0.2 * vn2(lp.xz * 14.0);
  } else if (mat == 14) {                          // hedge / bush: dense leaf clumps
    float c1 = cell(vW.xz * 2.4 + vW.y * 1.7).x;
    s.albedo *= 0.78 + 0.45 * smoothstep(0.1, 0.6, c1);
  }
  return s;
}

vec3 envSky(vec3 R) {
  float t = smoothstep(-0.25, 0.55, R.y);
  vec3 sky = mix(uFogCol, uAmbSky * 1.5 + vec3(0.1), t);
  float sun = pow(max(dot(R, normalize(uSunDir)), 0.0), 220.0);
  return mix(uAmbGround * 0.9, sky, t) + uSunCol * sun * 3.0;
}

// ground / road surface materials, driven by the code in the vertex colour alpha
vec3 groundAlbedo(vec3 base, float code, out float wetMask, out float gloss) {
  wetMask = 0.0; gloss = 0.0;
  vec2 xz = vW.xz;
  float lat = vUV.x, along = vUV.y;
  // ---- place grounds (GC_FIELD 208, GC_SAND 215, GC_SNOW 225, GC_WATER 235) ----
  if (code > 0.9 && code < 0.95) {                 // sea water: rolling swell, glints, foam where it meets the sand
    float t = uTime;
    float sw = vn2(xz * 0.08 + vec2(t * 0.05, t * 0.03)) * 0.6 + vn2(xz * 0.31 - vec2(t * 0.11, -t * 0.07)) * 0.4;
    float ch = vn2(xz * 1.7 + vec2(t * 0.6, t * 0.4)) * 0.5 + vn2(xz * 3.9 - vec2(t * 0.9, t * 0.3)) * 0.5;
    vec3 c = base * (0.82 + 0.3 * sw);
    c = mix(c, base * vec3(0.7, 1.15, 1.1), (1.0 - clamp((abs(lat) - 26.0) / 40.0, 0.0, 1.0)) * step(20.0, abs(lat)) * 0.45);   // shallow turquoise near the beach
    float d = abs(lat) - 26.0;
    float foam = smoothstep(2.4, 0.0, d + 1.2 * sin(along * 0.11 + t * 1.3) + 0.8 * (ch - 0.5)) * step(-3.0, d);
    foam += smoothstep(0.78, 0.92, ch) * 0.25;
    c = mix(c, vec3(0.93, 0.97, 1.0), clamp(foam, 0.0, 1.0) * 0.85);
    gloss = 0.7 * (1.0 - clamp(foam, 0.0, 1.0));
    return c;
  }
  if (code > 0.86 && code <= 0.9) {                // snow: soft drifts, cold blue hollows, sparkles near the camera
    float dr = fbm2c(xz * 0.09);
    float rip = vn2(xz * vec2(0.6, 1.4) + 3.0);
    vec3 c = base * (0.9 + 0.12 * dr);
    c = mix(c, c * vec3(0.82, 0.88, 1.06), smoothstep(0.5, 0.25, dr) * 0.6);
    c *= 0.96 + 0.06 * rip;
    if (length(vW - uCam) < 30.0) { float sp = h21(floor(xz * 23.0)); c += vec3(0.35) * step(0.985, sp) * (0.5 + 0.5 * sin(uTime * 3.0 + sp * 40.0)); }
    c = mix(c, c * vec3(0.78, 0.75, 0.7), smoothstep(8.5, 7.2, abs(lat)) * 0.35);       // grey slush where it meets the pavement
    gloss = 0.08;
    return c;
  }
  if (code > 0.83 && code <= 0.86) {               // beach sand: ripples, shells, darker wet sand by the water
    float rip = sin(dot(xz, vec2(0.83, 0.55)) * 3.1 + vn2(xz * 0.4) * 4.0) * 0.5 + 0.5;
    vec3 c = base * (0.9 + 0.12 * fbm2c(xz * 0.12)) * (0.95 + 0.07 * rip);
    if (length(vW - uCam) < 35.0) c *= 0.94 + 0.1 * vn2(xz * 19.0);
    float shell = step(0.993, h21(floor(xz * 6.0)));
    c = mix(c, vec3(0.98, 0.9, 0.86), shell * 0.8);
    float wetS = smoothstep(19.0, 25.5, abs(lat));
    c *= 1.0 - 0.32 * wetS;
    gloss = 0.25 * wetS;
    return c;
  }
  if (code > 0.8 && code <= 0.83) {                // ploughed field: furrows along the road, clods, a green tinge of sprouts
    float f = sin(lat * 4.2) * 0.5 + 0.5;
    vec3 c = base * (0.82 + 0.3 * f) * (0.88 + 0.2 * fbm2c(xz * 0.2));
    float sprout = smoothstep(0.55, 0.75, vn2(xz * 0.05 + 11.0)) * smoothstep(0.6, 0.95, f);
    c = mix(c, vec3(0.42, 0.55, 0.2), sprout * 0.6);
    c = mix(c, vec3(0.78, 0.66, 0.32), smoothstep(0.66, 0.8, vn2(xz * 0.03 + 5.0)) * 0.7);   // stubble patches of harvested wheat
    return c;
  }
  if (code > 0.7 && code <= 0.8) {                 // grass
    float patch1 = fbm2c(xz * 0.07);
    float patch2 = vn2(xz * 0.45);
    float dcamG = length(vW - uCam);
    float blades = dcamG < 40.0 ? vn2(xz * vec2(11.0, 13.0)) * 0.6 + vn2(xz * vec2(31.0, 37.0)) * 0.4 : 0.5;
    float stripe = step(0.5, fract(along / 4.5)) * 0.06;
    vec3 c = base * (0.86 + 0.3 * patch1 + 0.08 * patch2);
    c *= 0.93 + 0.12 * blades;
    c *= 1.0 - stripe;
    c = mix(c, c * vec3(1.25, 1.1, 0.7), smoothstep(0.62, 0.8, vn2(xz * 0.16 + 9.0)) * 0.35);   // sun-bleached patches
    c = mix(c, c * vec3(0.78, 0.9, 0.7), smoothstep(0.55, 0.3, patch1) * 0.5);                    // deep shade patches
    return c;
  }
  if (code > 0.5 && code <= 0.7) {                 // asphalt
    float dcam = length(vW - uCam);
    float near = 1.0 - smoothstep(26.0, 46.0, dcam);   // detail LOD: the expensive layers fade out with distance
    float sp = near > 0.0 ? h21(floor(xz * 38.0)) : 0.5;
    float coarse = near > 0.0 ? fbm2(xz * 0.6) : fbm2c(xz * 0.6);
    vec3 c = base * (0.88 + 0.2 * coarse) * (0.93 + 0.14 * sp);
    float wheel = smoothstep(0.55, 0.0, abs(abs(lat) - 2.15) - 0.15) * 0.08;
    wheel += smoothstep(0.5, 0.0, abs(abs(lat) - 0.7) - 0.1) * 0.05;
    c *= 1.0 - wheel;
    if (near > 0.0) {
      // only some of the slabs are cracked: ask that first, the search for the crack is the dear part
      if (h21(floor(xz * 0.55)) >= 0.62) { vec2 cl = cell(xz * 0.55); c *= 1.0 - 0.55 * smoothstep(0.05, 0.0, cl.y - cl.x) * near; }
      if (h21(floor(xz * 0.17 + 40.0)) >= 0.55) { vec2 cl2 = cell(xz * 0.17 + 40.0); c *= 1.0 - 0.6 * smoothstep(0.022, 0.0, cl2.y - cl2.x) * near; }
    }
    float patchTone = smoothstep(0.62, 0.7, vn2(xz * 0.08 + 3.0));
    c *= 1.0 - 0.1 * patchTone;
    // patched repair strip + the odd oil stain
    float rep = smoothstep(0.7, 0.9, vn2(xz * 0.22 + 21.0));
    if (rep > 0.0) c *= 1.0 - 0.18 * rep * smoothstep(0.35, 0.2, vn2(xz * 1.3));
    wetMask = uWet > 0.0 ? smoothstep(0.38, 0.62, fbm2c(xz * 0.09 + 7.0)) : 0.0;
    gloss = 0.25;
    return c;
  }
  if (code > 0.3 && code <= 0.5) {                 // pavement slabs
    float su = fract(along / 1.6), sl = fract(lat / 1.1 + 0.5);
    vec2 slab = vec2(floor(along / 1.6), floor(lat / 1.1 + 0.5));
    float tone = 0.9 + 0.14 * h21(slab);
    float joint = smoothstep(0.0, 0.018, min(su, 1.0 - su) * 1.6) * smoothstep(0.0, 0.02, min(sl, 1.0 - sl) * 1.1);
    vec3 c = base * tone * mix(0.6, 1.0, joint);
    c *= 0.94 + 0.1 * (length(vW - uCam) < 40.0 ? vn2(xz * 14.0) : 0.5);
    c *= 1.0 - 0.1 * smoothstep(0.55, 0.8, fbm2c(xz * 0.35));
    // chewing gum, leaves of dirt
    float dirt = smoothstep(0.76, 0.9, vn2(xz * 3.0 + 5.0));
    c = mix(c, c * 0.72, dirt * 0.4);
    wetMask = 0.5; gloss = 0.15;
    return c;
  }
  if (code > 0.1 && code <= 0.3) {                 // kerb stone
    float n = vn2(xz * 12.0) * 0.4 + vn2(xz * 3.0) * 0.6;
    vec3 c = base * (0.88 + 0.2 * n);
    c *= mix(0.85, 1.0, smoothstep(0.0, 0.5, fract(along / 2.0)));
    return c;
  }
  if (code <= 0.1) {                               // painted markings
    float wear = vn2(xz * 5.0) * 0.5 + vn2(xz * 22.0) * 0.5;
    float a = smoothstep(0.18, 0.5, wear);
    return base * mix(0.55, 1.05, a);
  }
  return base;
}

bool gKill = false;
void shade() {
  float ex4 = floor(vExtra * 0.25 + 0.001);
  int mat = int(ex4);
  float flash = clamp(vExtra - ex4 * 4.0, 0.0, 1.0);
#ifdef FADE
  float vis = fadeVis();
  if (vis < 0.999 && vis < ign(gl_FragCoord.xy)) { gKill = true; return; }
#endif
  if (uMode == 10 || uMode == 11) {
    // outline: dark ink tinted by the base colour so it stays friendly, melting into haze at distance
    vec3 ink = vCol * 0.2 + vec3(0.03, 0.02, 0.06);
    float d = length(vW - uCam);
    ink = mix(ink, uFogCol * 0.55, smoothstep(40.0, 130.0, d) * 0.7);
    fragColor = vec4(fogIt(ink), 1.0);
    return;
  }
  if (uMode == 3) {                       // blob contact shadow: alpha from radial uv
    float r = length(vUV * 2.0 - 1.0);
    float a = vExtra * smoothstep(1.0, 0.2, r);
    fragColor = vec4(vec3(0.04, 0.03, 0.1), a * 0.42);
    return;
  }
  if (uMode == 8) {                       // sky objects (clouds, sun): hemisphere-shaded, no fog
    vec3 N = normalize(vN);
    float up = N.y * 0.5 + 0.5;
    vec3 c = vCol * mix(vec3(0.72, 0.76, 0.9), vec3(1.0), smoothstep(0.1, 0.9, up));
    c = mix(c, vCol, flash);
    fragColor = vec4(c * uTint, 1.0);
    return;
  }
  if (uMode == 9) { fragColor = vec4(vVC.rgb * uTint, 1.0); return; }
  if (uMode >= 4 && uMode <= 6) {         // glow / alpha / additive particles, unlit
    float r = length(vUV * 2.0 - 1.0);
    float a;
    if (uMode == 5) a = vExtra * smoothstep(1.0, 0.0, r);
    else if (uMode == 6) a = vExtra * smoothstep(1.0, 0.0, r);
    else a = vExtra;
    vec3 c = vCol;
    if (uMode == 4) { a = vExtra * (r < 1.0 ? 1.0 : 0.0); c = c * (1.0 - 0.35 * r); }   // opaque paper bits: full colour by day, no lamp boost at night
    if (uMode == 6) c *= 1.9;
    fragColor = vec4(c, a);
    return;
  }
  if (uMode == 13) {                      // translucent lit glass / decals: alpha in extra, shaded by the normal
    vec3 N = normalize(vN);
    vec3 V = normalize(uCam - vW);
    float fr = pow(max(1.0 - abs(dot(N, V)), 0.0), 2.5);   // rounding can make it negative, and a pixel that is no number blooms over the whole street
    vec3 refl = envSky(reflect(-V, N));
    vec3 c = mix(vCol, refl, 0.25 + 0.6 * fr);
    float streak = smoothstep(0.05, 0.0, abs(fract((vLocal.x * 0.8 + vLocal.y * 0.7) * 0.8) - 0.35) - 0.06);
    c += vec3(0.5) * streak * 0.35;
    fragColor = vec4(fogIt(c), clamp(vExtra, 0.0, 1.0) * (0.55 + 0.45 * fr + 0.4 * streak));
    return;
  }

  if (mat == 15) {                         // emissive: windows, lamps, lights. HDR so it blooms
    vec3 e = vCol * (1.0 + 1.4 * uGlowK) * (1.0 - flash) + vec3(flash);
    fragColor = vec4(fogIt(e * uTint), 1.0);
    return;
  }
  vec3 N = normalize(vN);
  if (!gl_FrontFacing && uMode != 2) N = -N;
  vec3 V = normalize(uCam - vW);
  vec3 L = normalize(uSunDir);
  vec3 albedo = vCol;
  float ao = 1.0;
  float gloss = 0.0, metal = 0.0, rough = 0.0;
  float wetMask = 0.0, groundGloss = 0.0;
  bool isGround = false;
  if (uMode == 2) {                       // static vertex-coloured world (road, lawn, hills): material code in alpha
    isGround = true;
    albedo = groundAlbedo(vVC.rgb, vVC.a, wetMask, groundGloss);
  } else if (uMode == 12) {               // grass tufts
    albedo = vCol * mix(0.55, 1.18, clamp(vVC.a, 0.0, 1.0));
    N = normalize(vec3(N.x * 0.35, 1.0, N.z * 0.35));
    ao = mix(0.72, 1.0, clamp(vVC.a, 0.0, 1.0));
  } else {
    Surf sf = material(mat, albedo, vLocal, normalize(vNL));
    albedo = sf.albedo; gloss = sf.gloss; metal = sf.metal; rough = sf.rough;
    ao = mix(0.5, 1.0, vVC.a);
    if (mat == 11 || mat == 14) ao = mix(0.78, 1.0, vVC.a);
  }
  // wet streets (night rain): darker and mirror-like
  float wet = uWet * (isGround ? wetMask : 0.0);
  if (isGround && uWet > 0.0 && groundGloss > 0.0) {
    // two noise taps for the puddle shape and one for the ripples (this used to be a 4-octave fbm and two ripple taps:
    // the wet ground is the most expensive thing in the night-rain shift)
    float pn = vn2(vW.xz * 0.11 + 7.0) * 0.64 + vn2(vW.xz * 0.23 + 3.0) * 0.36;
    float pud = smoothstep(0.45, 0.62, pn) * uWet;
    wet = max(wet * 0.55, pud) * (vVC.a < 0.7 ? 1.0 : 0.0);
    albedo *= 1.0 - 0.38 * wet;
    float rp = vn2(vW.xz * 7.0 + uTime * 0.45) - 0.5;
    N = normalize(N + vec3(rp, 0.0, fract(rp * 13.7 + 0.5) - 0.5) * 0.06 * (1.0 - wet));
  }
  vec3 amb = mix(uAmbGround, uAmbSky, N.y * 0.5 + 0.5);
  float ndl = dot(N, L);
  float sh = (uMode == 12) ? 1.0 : shadowAt(vW, N);
  float band;
  float w = ndl * 0.5 + 0.5;
  vec3 lit;
  float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0) * uRim;
  if (uMode == 1 || uMode == 12 || isGround) {   // soft shading: wrap light, warm bounce in the shade
    band = smoothstep(0.12, 0.92, w);
    if (isGround) band = smoothstep(0.35, 0.8, w);
    vec3 direct = uSunCol * band * sh;
    vec3 shadeFill = vec3(0.16, 0.06, 0.03) * (1.0 - band) * 0.5;
    lit = albedo * (amb * ao + direct * ao + shadeFill);
    lit += uRimCol * rim * 0.8 * (0.35 + 0.65 * sh);
    float spec = pow(max(dot(N, normalize(L + V)), 0.0), 40.0);
    lit += uSunCol * spec * 0.1 * sh;
  } else {                                        // toon: soft-edged bands, shadow-mapped
    band = smoothstep(0.37, 0.47, w) * 0.55 + smoothstep(0.58, 0.68, w) * 0.45;
    vec3 direct = uSunCol * band * sh;
    vec3 cool = amb * vec3(0.94, 0.97, 1.08);
    lit = albedo * (cool * ao + direct * ao);
    lit += uRimCol * rim * 0.6 * (0.4 + 0.6 * sh);
  }
  if (mat == 11 || mat == 14 || uMode == 12) lit += albedo * (uSunCol * 0.3 * (0.6 + 0.4 * N.y) + amb * 0.4 + vec3(0.02, 0.05, 0.03));   // leaves let light through: no black shade side
  // bounce from the ground on downward facing surfaces
  lit += albedo * uAmbGround * 0.5 * max(-N.y, 0.0) * 0.4;
  // gloss: broad sheen + tight highlight + sky reflection
  if (gloss > 0.0) {
    vec3 R = reflect(-V, N);
    float fr = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 env = envSky(R);
    float hl = pow(max(dot(N, normalize(L + V)), 0.0), mix(90.0, 22.0, rough));
    float hb = pow(max(dot(N, normalize(L + V)), 0.0), 14.0);
    vec3 specC = mix(vec3(1.0), albedo * 1.4, metal);
    lit = mix(lit, lit * 0.6 + env * albedo * 0.9, metal * 0.5);
    lit += specC * uSunCol * (hl * 0.95 + hb * 0.12) * gloss * sh;
    lit += env * (0.04 + 0.22 * fr) * gloss * (1.0 - metal * 0.4);
  }
  if (isGround && (groundGloss > 0.0 || wet > 0.0)) {
    vec3 R = reflect(-V, vec3(0, 1, 0));
    float fr = pow(1.0 - max(V.y, 0.0), 4.0);
    vec3 env = envSky(R);
    float g = groundGloss * 0.25 + wet * 1.1;
    lit += env * (0.03 + 0.5 * fr) * g;
    lit += uSunCol * pow(max(dot(R, L), 0.0), 60.0) * wet * sh * 1.2;
  }
  // lamps and windows: warm point lights (night), fire glow (day and night)
  for (int i = 0; i < 12; i++) {
    if (i >= uNL) break;
    vec3 d = uLP[i].xyz - vW;
    float dist = length(d);
    float r = uLP[i].w;
    if (dist > r) continue;
    float att = 1.0 - dist / r; att *= att;
    float nl = clamp(dot(N, d / max(dist, 0.001)) * 0.6 + 0.4, 0.0, 1.0);
    vec3 lc = uLC[i].rgb;
    lit += albedo * lc * att * nl * 1.25;
    if (i < 4 && (wet > 0.0 || gloss > 0.0)) {   // highlights from the four strongest lights only
      vec3 Hh = normalize(normalize(d) + V);
      lit += lc * att * pow(max(dot(N, Hh), 0.0), 50.0) * (wet * 1.6 + gloss * 0.6);
    }
  }
  lit = mix(lit, vec3(1.0), flash * 0.85);
  lit *= uTint;
  fragColor = vec4(fogIt(lit), 1.0);
}

#ifdef FADE
void main() { shade(); if (gKill) discard; }
#else
void main() { shade(); }
#endif
#endif
)GLSL";

// one triangle that covers the whole target, made from the vertex number: no vertex buffer to fill
const char* kPostVs = R"GLSL(
#version 330
out vec2 fragTexCoord;
void main() { vec2 p = vec2((gl_VertexID & 1) * 4 - 1, (gl_VertexID & 2) * 2 - 1); fragTexCoord = p * 0.5 + 0.5; gl_Position = vec4(p, 0.0, 1.0); }
)GLSL";

// bright pass + downsample (also used as plain downsample with threshold 0)
const char* kBrightFs = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 uTexel;
uniform float uThreshold;
out vec4 finalColor;
void main() {
  vec3 c = vec3(0.0);
  c += texture(texture0, fragTexCoord + uTexel * vec2(-1, -1)).rgb;
  c += texture(texture0, fragTexCoord + uTexel * vec2(1, -1)).rgb;
  c += texture(texture0, fragTexCoord + uTexel * vec2(-1, 1)).rgb;
  c += texture(texture0, fragTexCoord + uTexel * vec2(1, 1)).rgb;
  c *= 0.25;
  float l = max(c.r, max(c.g, c.b));
  float k = max(l - uThreshold, 0.0) / max(l, 0.0001);
  k = k * k / (k + 0.15);   // soft knee
  finalColor = vec4(min(c * k, vec3(8.0)), 1.0);
}
)GLSL";

const char* kBlurFs = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 uDir;
out vec4 finalColor;
void main() {
  vec3 c = texture(texture0, fragTexCoord).rgb * 0.2270270;
  c += texture(texture0, fragTexCoord + uDir * 1.3846153).rgb * 0.3162162;
  c += texture(texture0, fragTexCoord - uDir * 1.3846153).rgb * 0.3162162;
  c += texture(texture0, fragTexCoord + uDir * 3.2307692).rgb * 0.0702702;
  c += texture(texture0, fragTexCoord - uDir * 3.2307692).rgb * 0.0702702;
  finalColor = vec4(c, 1.0);
}
)GLSL";

const char* kPostFs = R"GLSL(
#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;   // HDR scene
uniform sampler2D texture1;   // bloom (near)
uniform sampler2D texture2;   // bloom (wide)
uniform sampler2D texture3;   // depth
uniform float uExposure;
uniform float uSat;
uniform float uCon;
uniform float uVig;
uniform vec3 uTint;
uniform vec3 uLift;
uniform vec3 uGain;
uniform float uFlash;
uniform vec2 uRes;
uniform float uDamage;
uniform float uDesat;
uniform float uBloom;
uniform float uSsao;
uniform vec2 uNearFar;
uniform float uTime;
out vec4 finalColor;

float linZ(float d) { float n = uNearFar.x, f = uNearFar.y; return n * f / (f - d * (f - n)); }

float ssao(vec2 uv) {
  float d0 = texture(texture3, uv).r;
  if (d0 >= 0.9999) return 1.0;
  float z0 = linZ(d0);
  float rad = clamp(0.55 / z0, 0.0015, 0.03);        // 0.55 m in screen space
  float asp = uRes.x / uRes.y;
  float rot = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  float occ = 0.0;
  for (int i = 0; i < 10; i++) {
    float a = rot + float(i) * 2.399963;
    float r = rad * sqrt((float(i) + 0.5) / 10.0);
    vec2 o = vec2(cos(a), sin(a) * asp) * r;
    float z = linZ(texture(texture3, uv + o).r);
    float dz = z0 - z;                                 // positive when the neighbour is in front
    float range = smoothstep(1.6, 0.35, abs(dz));
    occ += smoothstep(0.03, 0.45, dz) * range;
  }
  return 1.0 - occ / 10.0 * 0.9;
}

void main() {
  vec2 uv = fragTexCoord;
  vec3 c = texture(texture0, uv).rgb;
  if (uSsao > 0.0) { float ao = ssao(uv); c *= mix(1.0, ao, uSsao); }
  if (uBloom > 0.0) c += (texture(texture1, uv).rgb * 0.7 + texture(texture2, uv).rgb * 0.9) * uBloom;
  c *= uExposure * uTint;
  // filmic shoulder: gentle toe, rolls highlights off instead of clipping
  vec3 x = max(c, 0.0);
  vec3 sh = x * (1.0 + x / 6.0) / (1.0 + x);
  c = mix(x, sh * 1.12, smoothstep(0.55, 1.4, x));
  c = min(c, vec3(1.35));
  float l = dot(c, vec3(0.299, 0.587, 0.114));
  c = mix(vec3(l), c, uSat * (1.0 - uDesat));
  c = c * uGain + uLift * (1.0 - c);
  c = (c - 0.5) * uCon + 0.5;
  vec2 q = uv * 2.0 - 1.0;
  float v = 1.0 - uVig * pow(dot(q, q) * 0.5, 1.4);
  c *= v;
  c += vec3(1.0, 0.1, 0.05) * uDamage * 0.35 * dot(q, q);
  c = mix(c, vec3(1.0), clamp(uFlash, 0.0, 1.0));
  // a little dither against banding in the sky gradient
  c += (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
  finalColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
)GLSL";

}  // namespace cc
