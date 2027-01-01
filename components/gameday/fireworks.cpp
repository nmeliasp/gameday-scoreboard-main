#include "fireworks.h"

#include <cmath>
#include <cstring>

#include "px565.h"

namespace fireworks {

namespace {

constexpr uint32_t kPalette[] = {0xFF3030, 0xFF8C1A, 0xFFC83C, 0x3CFF5A, 0x3CD2FF,
                                 0x4A6BFF, 0xB44CFF, 0xFF4CC8, 0xFFFFFF};
constexpr int kColors = sizeof(kPalette) / sizeof(kPalette[0]);
constexpr uint32_t kGold = 0xFFB43C, kEmberRgb = 0xFF9A40, kHeadRgb = 0xFFE6B4;
constexpr float kTau = 6.2831853f;

enum : uint8_t { kPeony = 0, kTwoTone, kRing, kWillowShape, kCrackle, kDoubleRing, kShapes };

uint32_t next(Show &s) {
  uint32_t x = s.rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return s.rng = x ? x : 0x9E3779B9u;
}
float frand(Show &s) { return (next(s) >> 8) * (1.0f / 16777216.0f); }
float frange(Show &s, float a, float b) { return a + (b - a) * frand(s); }
uint32_t pick_color(Show &s) { return kPalette[next(s) % kColors]; }

float scale(const Show &s) { return s.h / 64.0f; }

// Lowest row bursts may reach
float burst_floor(const Show &s) { return s.h * (s.message[0] || s.title[0] ? 0.46f : 0.6f); }

void add_spark(Show &s, float x, float y, float vx, float vy, float life, uint32_t rgb, uint8_t kind) {
  if (s.n_sparks >= kMaxSparks)
    return;
  Spark &p = s.sparks[s.n_sparks++];
  p.x = x;
  p.y = y;
  p.vx = vx;
  p.vy = vy;
  p.life = life;
  p.age = 0;
  p.rgb = rgb;
  p.kind = kind;
}

void launch(Show &s) {
  for (Rocket &r : s.rockets) {
    if (r.on)
      continue;
    const float k = scale(s);
    r.on = true;
    r.x = frange(s, s.w * 0.15f, s.w * 0.85f);
    r.y = (float) s.h;
    r.burst_y = frange(s, s.h * 0.12f, burst_floor(s));
    r.vy = -std::sqrt(2.0f * 45.0f * k * (s.h - r.burst_y)) * 1.05f;
    r.rgb = pick_color(s);
    do
      r.rgb2 = pick_color(s);
    while (r.rgb2 == r.rgb);
    r.shape = (uint8_t) (next(s) % kShapes);
    return;
  }
}

void burst(Show &s, const Rocket &r) {
  const float k = scale(s);
  const float base = frange(s, 40.0f, 54.0f) * k;
  switch (r.shape) {
    case kRing: {
      const int n = 30;
      const float off = frand(s) * kTau;
      for (int i = 0; i < n; i++) {
        const float a = off + kTau * i / n;
        add_spark(s, r.x, r.y, std::cos(a) * base, std::sin(a) * base, frange(s, 1.1f, 1.4f), r.rgb, kPlain);
      }
      break;
    }
    case kDoubleRing: {
      const int n = 24;
      const float off = frand(s) * kTau;
      for (int i = 0; i < n; i++) {
        const float a = off + kTau * i / n;
        add_spark(s, r.x, r.y, std::cos(a) * base, std::sin(a) * base, frange(s, 1.1f, 1.4f), r.rgb, kPlain);
        add_spark(s, r.x, r.y, std::cos(a) * base * 0.55f, std::sin(a) * base * 0.55f, frange(s, 0.9f, 1.2f), r.rgb2,
                  kPlain);
      }
      break;
    }
    case kWillowShape: {
      const int n = 40;
      for (int i = 0; i < n; i++) {
        const float a = frand(s) * kTau, v = base * frange(s, 0.55f, 0.85f);
        add_spark(s, r.x, r.y, std::cos(a) * v, std::sin(a) * v, frange(s, 2.0f, 2.8f), kGold, kWillow);
      }
      break;
    }
    case kCrackle: {
      const int n = 44;
      for (int i = 0; i < n; i++) {
        const float a = frand(s) * kTau, v = base * frange(s, 0.4f, 1.0f);
        add_spark(s, r.x, r.y, std::cos(a) * v, std::sin(a) * v, frange(s, 1.2f, 1.8f), 0xE8E8FF, kGlitter);
      }
      break;
    }
    default: {
      const int n = 42;
      for (int i = 0; i < n; i++) {
        const float a = frand(s) * kTau, v = base * (0.55f + 0.45f * std::sqrt(frand(s)));
        const uint32_t c = r.shape == kTwoTone && (i & 1) ? r.rgb2 : r.rgb;
        add_spark(s, r.x, r.y, std::cos(a) * v, std::sin(a) * v, frange(s, 1.0f, 1.6f), c,
                  frand(s) < 0.15f ? kGlitter : kPlain);
      }
      break;
    }
  }
  // The burst's white flash
  for (int i = 0; i < 6; i++) {
    const float a = frand(s) * kTau, v = frange(s, 4.0f, 10.0f) * k;
    add_spark(s, r.x, r.y, std::cos(a) * v, std::sin(a) * v, 0.18f, 0xFFFFFF, kPlain);
  }
}

uint32_t mix(uint32_t a, uint32_t b, float t) {
  auto ch = [t](uint32_t x, uint32_t y, int sh) {
    const float v = ((x >> sh) & 255) * (1 - t) + ((y >> sh) & 255) * t;
    return (uint32_t) v << sh;
  };
  return ch(a, b, 16) | ch(a, b, 8) | ch(a, b, 0);
}

void glow_add(Show &s, int x, int y, uint32_t rgb, float b) {
  const int k = s.h >= 128 ? 2 : 1;
  for (int j = 0; j < k; j++)
    for (int i = 0; i < k; i++) {
      const int px = x + i, py = y + j;
      if (px < 0 || py < 0 || px >= s.w || py >= s.h)
        continue;
      uint8_t *g = s.glow + (py * s.w + px) * 3;
      const int add[3] = {(int) (((rgb >> 16) & 255) * b), (int) (((rgb >> 8) & 255) * b), (int) ((rgb & 255) * b)};
      for (int c = 0; c < 3; c++) {
        const int v = g[c] + add[c];
        g[c] = (uint8_t) (v > 255 ? 255 : v);
      }
    }
}

}  // namespace

void begin(Show &s, int w, int h, uint8_t *glow, uint32_t seed, const char *title, const char *message) {
  s.w = w;
  s.h = h;
  s.glow = glow;
  std::memset(glow, 0, (size_t) w * h * 3);
  s.n_sparks = 0;
  for (Rocket &r : s.rockets)
    r.on = false;
  s.rng = seed ? seed : 0x2545F491u;
  s.t = 0;
  s.next_launch = 0.15f;
  s.next_finale = 16.0f;
  s.finale_left = 0;
  std::strncpy(s.title, title ? title : "", sizeof s.title - 1);
  s.title[sizeof s.title - 1] = 0;
  std::strncpy(s.message, message ? message : "", sizeof s.message - 1);
  s.message[sizeof s.message - 1] = 0;
}

void step(Show &s, float dt) {
  if (dt > 0.1f)
    dt = 0.1f;
  const float k = scale(s);
  s.t += dt;

  // Trails: the glow fades each step
  const int keep = (int) (256.0f * std::pow(0.76f, dt / 0.033f));
  const int n = s.w * s.h * 3;
  for (int i = 0; i < n; i++)
    s.glow[i] = (uint8_t) ((s.glow[i] * keep) >> 8);

  // Launches, with a finale now and then
  if (s.t >= s.next_finale && s.finale_left == 0) {
    s.finale_left = 6;
    s.next_finale = s.t + frange(s, 18.0f, 24.0f);
  }
  if (s.t >= s.next_launch) {
    launch(s);
    if (s.finale_left > 0) {
      s.finale_left--;
      s.next_launch = s.t + frange(s, 0.15f, 0.3f);
    } else {
      if (frand(s) < 0.25f)
        launch(s);
      s.next_launch = s.t + frange(s, 0.5f, 1.2f);
    }
  }

  // Rockets climb, shed embers, then burst
  for (Rocket &r : s.rockets) {
    if (!r.on)
      continue;
    r.vy += 45.0f * k * dt;
    r.y += r.vy * dt;
    r.x += frange(s, -3.0f, 3.0f) * k * dt;
    add_spark(s, r.x + frange(s, -0.5f, 0.5f), r.y + 1, frange(s, -3, 3) * k, frange(s, 2, 8) * k, 0.35f, kEmberRgb,
              kEmber);
    glow_add(s, (int) r.x, (int) r.y, kHeadRgb, 1.0f);
    if (r.y <= r.burst_y || r.vy >= -6.0f * k) {
      r.on = false;
      burst(s, r);
    }
  }

  // Sparks drift, slow and fall
  int live = 0;
  for (int i = 0; i < s.n_sparks; i++) {
    Spark p = s.sparks[i];
    p.age += dt;
    if (p.age >= p.life || p.y > s.h + 2)
      continue;
    const bool willow = p.kind == kWillow;
    const float drag = std::exp(-(willow ? 3.0f : 2.4f) * dt);
    p.vx *= drag;
    p.vy = p.vy * drag + (willow ? 22.0f : p.kind == kEmber ? 10.0f : 16.0f) * k * dt;
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    const float left = 1.0f - p.age / p.life;
    float b = left * std::sqrt(left);
    uint32_t c = p.rgb;
    if (p.kind == kGlitter && p.age > p.life * 0.35f) {
      b = frand(s) < 0.45f ? 0.0f : 1.0f * left + 0.3f;
      c = mix(c, 0xFFFFFF, 0.6f);
    } else if (willow) {
      c = mix(kGold, 0xC04010, 1.0f - left);
    } else if (p.kind == kPlain && p.age < 0.12f) {
      c = mix(0xFFFFFF, c, p.age / 0.12f);
    }
    if (b > 0)
      glow_add(s, (int) std::lround(p.x), (int) std::lround(p.y), c, b > 1 ? 1 : b);
    s.sparks[live++] = p;
  }
  s.n_sparks = live;
}

void render(const Show &s, uint16_t *out, float words) {
  const int n = s.w * s.h;
  for (int i = 0; i < n; i++) {
    const uint8_t *g = s.glow + i * 3;
    out[i] = (uint16_t) (((g[0] >> 3) << 11) | ((g[1] >> 2) << 5) | (g[2] >> 3));
  }
  if (words <= 0)
    return;
  if (words > 1)
    words = 1;
  ::espn::Px565 p;
  p.px = out;
  p.w = p.stride = (int16_t) s.w;
  p.h = (int16_t) s.h;
  p.clip = ::espn::PxBox{0, 0, (int16_t) s.w, (int16_t) s.h};
  const int k = s.h >= 128 ? 2 : 1;
  // Black edge, then the words
  auto outlined = [&](const char *txt, int y, int sc, uint32_t rgb) {
    const int tw = ::espn::px_text_w(txt, sc);
    if (tw <= 0)
      return;
    const int x = (s.w - tw) / 2;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++)
        if (dx || dy)
          ::espn::px_text(p, x + dx * k, y + dy * k, txt, 0, sc);
    ::espn::px_text(p, x, y, txt, ::espn::rgb565(::espn::dim_rgb(rgb, (int) (words * 100))), sc);
  };
  // Title shimmers gold to white
  const float sh = 0.5f + 0.5f * std::sin(s.t * 2.2f);
  const uint32_t gold = mix(0xFFC030, 0xFFF4D0, sh);
  int sc = s.w >= 128 ? 3 * k : 2 * k;
  while (sc > 1 && ::espn::px_text_w(s.title, sc) > s.w - 2)
    sc--;
  const int msg_y = s.h - 7 * k;
  const int title_y = s.message[0] ? msg_y - 5 * sc - 4 * k : s.h - 5 * sc - 3 * k;
  if (s.title[0])
    outlined(s.title, title_y, sc, gold);
  if (s.message[0]) {
    int ms = k;
    if (::espn::px_text_w(s.message, ms) > s.w - 2 && ms > 1)
      ms--;
    outlined(s.message, msg_y, ms, 0xF0F0FF);
  }
}

}  // namespace fireworks
