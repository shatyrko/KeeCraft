// Liquid glass for the window of KeeWarden in the Umbriel compositor: the desktop behind the window is seen through a thick
// pane with a rounded edge. The middle is flat and frosted. Along the edge the glass curves away,
// and light bends there by Snell's law, so the picture is squeezed and turned over at the rim.
// Runs on the GPU below the pixels of the window. Works with Umbriel 1.1 (one pass, no blur input).
// refraction() and the light on the rim are adapted from Umbriel (MIT), see LICENSE-liquid-glass.txt.
uniform vec4 umbriel_corner_radius;

const float INDEX = 1.5;    // how strongly glass bends light
const float BEVEL = 38.0;   // width of the curved edge, in logical pixels
const float BEND = 58.0;    // how far the picture moves at the very edge
const float FRINGE = 0.07;  // red and blue bend a little differently
const float FROST = 40.0;   // how far the frosting reaches in the middle
const int TAPS = 32;        // samples of the frosting; more is smoother and costs more

float box(vec2 p, vec2 half_size, float radius) {
  vec2 q = abs(p) - half_size + radius;
  return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
}

// How far a ray is moved by the glass, 0 to 1. `s` is 0 where the glass is flat and 1 at the edge.
// The cross section of the edge is a squircle, height = (1 - s^4)^(1/4).
float refraction(float s) {
  float rise = s * s * s;
  float run = pow(max(1.0 - rise * s, 0.0), 0.75);
  vec2 into = vec2(rise, run) / length(vec2(rise, run));  // sine and cosine of the angle
  float sine = into.x / INDEX;
  float cosine = sqrt(1.0 - sine * sine);
  float bent = (into.x * cosine - into.y * sine) / (into.y * cosine + into.x * sine);
  return bent / sqrt(INDEX * INDEX - 1.0);
}

vec3 scene(vec2 uv) {
  return umbriel_sample(clamp(uv, vec2(0.001), vec2(0.999))).rgb;
}

vec4 backdrop(vec2 uv) {
  vec2 half_size = umbriel_size * 0.5;
  vec2 p = uv * umbriel_size - half_size;
  float radius = max(max(umbriel_corner_radius.x, umbriel_corner_radius.y),
                     max(umbriel_corner_radius.z, umbriel_corner_radius.w));
  // Menus are small and lie on text: they bend it only a little, and without colours
  bool small = umbriel_size.x < 620.0;
  float bevel = min(small ? 12.0 : BEVEL, min(half_size.x, half_size.y));
  float d = box(p, half_size, radius);
  // Rounder corners for the direction, or the corner shows a crease along its diagonal.
  float soft = min(radius + bevel, min(half_size.x, half_size.y));
  vec2 n = vec2(box(p + vec2(1.0, 0.0), half_size, soft) - box(p - vec2(1.0, 0.0), half_size, soft),
                box(p + vec2(0.0, 1.0), half_size, soft) - box(p - vec2(0.0, 1.0), half_size, soft));
  n /= max(length(n), 0.001);

  float s = clamp(1.0 + d / bevel, 0.0, 1.0);
  vec2 shift = n * refraction(s) * min(small ? 8.0 : BEND, bevel * 1.6) / umbriel_size;

  // The frosting fades out toward the edge: the rim is clear, so one sees the picture bend.
  float reach = small ? 16.0 : FROST * (1.0 - smoothstep(0.25, 0.7, s));
  vec3 colour = vec3(0.0);
  if (reach > 0.5) {
    float weights = 0.0;
    for (int i = 0; i < TAPS; i++) {
      float r = sqrt((float(i) + 0.5) / float(TAPS));
      float a = float(i) * 2.39996;
      float w = exp(-2.0 * r * r);
      colour += scene(uv - shift + vec2(cos(a), sin(a)) * r * reach / umbriel_size) * w;
      weights += w;
    }
    colour /= weights;
  } else {
    colour = vec3(scene(uv - shift * (1.0 - FRINGE)).r, scene(uv - shift).g, scene(uv - shift * (1.0 + FRINGE)).b);
  }

  // Light from the top left runs along the rim, and leaves on the far side.
  float facing = dot(n, normalize(vec2(-0.6, -0.8)));
  float lit = facing * facing * (facing > 0.0 ? 1.0 : 0.5);
  if (!small) colour += lit * (0.35 * smoothstep(-2.5, 0.0, d) + 0.16 * s * s * s);
  return vec4(clamp(colour, 0.0, 1.0), 1.0);
}
