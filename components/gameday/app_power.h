// The Power display: home solar, use and grid; pure.
#pragma once

#include <cstdint>
#include <string>

#include "apps.h"

namespace homepower {

// Which figure a Home Assistant sensor feeds.
enum class Kind : uint8_t { SOLAR = 0, HOME = 1, GRID = 2, kCount = 3 };

// Latest figures, in kW; grid below 0 exports.
struct Feed {
  float v[(int) Kind::kCount]{};
  bool has[(int) Kind::kCount]{};
  uint32_t at_ms[(int) Kind::kCount]{};
};

inline Feed &feed() {
  static Feed f;
  return f;
}

// From the YAML's sensors; NaN clears it.
void set(Kind k, float kw);

// "3.40", "12.3", "105"; kW, no sign.
std::string kw_text(float kw);

class PowerApp final : public espn::App {
 public:
  // Older than this shows gray.
  static constexpr uint32_t kStaleMs = 10 * 60 * 1000;

  espn::Display id() const override { return espn::Display::POWER; }
  const char *const *hosts() const override;
  void state(JsonObject out, int64_t now) const override;
  espn::AppContent content(int64_t now) const override;
  // Pushed by Home Assistant; never reads.
  uint32_t poll_ms(int64_t /*now*/) const override { return 3600000; }
  bool request(int64_t /*now*/, espn::AppRequest & /*out*/) override { return false; }
  void apply(bool /*ok*/, int64_t /*now*/) override {}
  void frame(int w, int h, int64_t now, espn::AppFrame &out) const override;
  uint32_t redraw_ms() const override { return 2000; }

 private:
  bool fresh_(Kind k) const;
  std::string ticker_() const;
};

}  // namespace homepower
