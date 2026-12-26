#version 450
// The picture of the game as it goes to the screen. PLAIN, SOFT, LINES, CRT, GLOW or PAD is defined by tools/make_shaders.py.
// After ff4tay-recomp's gx_tev.c (https://github.com/ff4tay-pixel/ff4tay-recomp, GPL-3.0-or-later).
//
// A dot of the game is a square of DOT of ours, and is read at its middle.
layout(location = 0) in vec4 color;
layout(location = 1) in vec2 at;
layout(location = 0) out vec4 result;
layout(binding = 0) uniform sampler2D map;
uniform vec4 picture;  // How wide and how high it is, how many of ours a dot has, and where the first dot begins.
uniform vec4 strength;  // Of the colors: 1 is the game's own.
// What takes long is found once for each dot of the game, and not for the nine or so of ours it becomes: GLOW draws a picture of
// one pixel for each dot, and CRT reads it.
layout(binding = 1) uniform sampler2D found;
uniform vec4 cells;  // How many dots there are across and down.

#define DOT picture.z
#define FINE (1.0 / picture.z)

vec4 dot_at(vec2 p) {
  vec2 last = vec2(picture.x - picture.w, picture.y) / DOT;
  vec2 middle = (clamp(floor(p), vec2(0.0), floor(last - 0.01)) + 0.5) * DOT + vec2(picture.w, 0.0);
  return textureLod(map, clamp(middle, vec2(0.5), picture.xy - 0.5) / picture.xy, 0.0);
}

#if defined(SOFT) || defined(CRT)
vec4 soft(vec2 p, float over) {  // Two dots blend over that much of each.
  vec2 corner = floor(p - 0.5) + 0.5, mixed = smoothstep(0.0, 1.0, (p - corner - 0.5) / over + 0.5);
  return mix(mix(dot_at(corner), dot_at(corner + vec2(1.0, 0.0)), mixed.x), mix(dot_at(corner + vec2(0.0, 1.0)), dot_at(corner + vec2(1.0, 1.0)), mixed.x), mixed.y);
}
#endif

#ifdef GLOW
vec4 glow(vec2 m) {
  vec3 light = vec3(0.0);
  float total = 0.0;
  for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) {
    vec2 away = vec2(float(x), float(y));
    float weight = exp(-0.4 * dot(away, away));
    vec3 near = dot_at(m + away).rgb;
    light += near * near * weight;
    total += weight;
  }
  return vec4(light / total, 1.0);
}
#endif

#ifdef PAD
// The GamePad's 480 rows, from the 720 that are ready. A scene has three there to a dot, a light one between two dark, which made smaller
// are all alike: of those it takes the light one and one dark. The rest, by how much of it is over the scene, is only made smaller.
vec4 smaller(void) {
  float row = floor(at.y * picture.y / 1.5);
  vec3 lined = textureLod(map, vec2(at.x, (row * 1.5 + 1.5 - 0.5 * mod(row, 2.0)) / picture.y), 0.0).rgb;
  vec4 all = textureLod(map, at, 0.0);
  return vec4(mix(all.rgb, lined, all.a), 1.0);
}
#endif

void main() {
#if defined(PAD)
  result = smaller();
#elif defined(GLOW)
  result = glow(floor(at * cells.xy) + 0.5);
#else
  vec2 p = (at * picture.xy - vec2(picture.w, 0.0)) / DOT;
#if defined(SOFT)
  vec4 c = soft(p, 0.9);  // With 3 of ours to a dot, 23% of the next one at its side: between Sharp, and Bilinear with 33%.
#elif defined(LINES)
  vec4 c = dot_at(p);
  c.rgb = min(c.rgb * mix(0.62, 1.12, 0.5 - 0.5 * cos(6.2831853 * p.y)), vec3(1.0));
#elif defined(CRT)
  // Lines that bright colors widen, a red, a green and a blue stripe to each dot, and the light of what is around.
  vec4 c = soft(p, 0.6);
  float light = max(c.r, max(c.g, c.b)), fine = 1.0 - smoothstep(0.25, 0.5, FINE);
  float line = mix(1.0, mix(mix(0.45, 0.75, light), 1.2, 0.5 - 0.5 * cos(6.2831853 * p.y)), fine);
  vec3 stripes = 1.0 + 0.22 * fine * cos(6.2831853 * (p.x - vec3(1.0, 3.0, 5.0) / 6.0));
  c.rgb = min(c.rgb * line * stripes * 1.08 + 0.14 * textureLod(found, p / cells.xy, 0.0).rgb, vec3(1.0));
#else
  vec4 c = texture(map, at);
#endif
  c.rgb = clamp(mix(vec3(dot(c.rgb, vec3(0.299, 0.587, 0.114))), c.rgb, strength.x), 0.0, 1.0);
  result = c * color;
#endif
}
