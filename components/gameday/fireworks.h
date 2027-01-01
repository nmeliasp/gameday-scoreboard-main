// Fireworks over a caption; pure
#pragma once

#include <cstdint>

namespace fireworks {

constexpr int kMaxSparks = 420;
constexpr int kMaxRockets = 6;
constexpr uint32_t kStepMs = 33;

// Spark kinds: plain, glitter, willow, ember
enum : uint8_t { kPlain = 0, kGlitter, kWillow, kEmber };

struct Spark {
  float x, y, vx, vy;
  float life, age;  // seconds
  uint32_t rgb;
  uint8_t kind;
};

struct Rocket {
  float x, y, vy, burst_y;
  uint32_t rgb, rgb2;
  uint8_t shape;
  bool on;
};

struct Show {
  int w{0}, h{0};
  uint8_t *glow{nullptr};  // RGB888 trails, w*h*3, caller's
  Spark sparks[kMaxSparks];
  int n_sparks{0};
  Rocket rockets[kMaxRockets];
  uint32_t rng{1};
  float t{0}, next_launch{0}, next_finale{16};
  int finale_left{0};
  char title[16]{}, message[24]{};
};

// glow holds w*h*3 bytes
void begin(Show &s, int w, int h, uint8_t *glow, uint32_t seed, const char *title, const char *message);
// Advances dt seconds
void step(Show &s, float dt);
// RGB565 out, stride w; words fade 0-1
void render(const Show &s, uint16_t *out, float words);

}  // namespace fireworks
