// The Power display: home solar, use and grid; pure.
#pragma once

#include <cstdint>
#include <string>

#include "apps.h"

namespace homepower {

// Which figure a Home Assistant sensor feeds.
enum class Kind : uint8_t { SOLAR = 0, HOME = 1, GRID = 2, kCount = 3 };

constexpr int kHours = 24;

// Latest figures, in kW; grid below 0 exports.
struct Feed {
  float v[(int) Kind::kCount]{};
  bool has[(int) Kind::kCount]{};
  uint32_t at_ms[(int) Kind::kCount]{};
  // Today's hours from Home Assistant, kWh each
  float imp[kHours]{}, exp[kHours]{}, sun[kHours]{};
  uint8_t hours{0};  // hours sent, midnight on; 0 none
  uint32_t hours_ms{0};
  uint32_t gen{0};  // bumps on each new set
};

inline Feed &feed() {
  static Feed f;
  return f;
}

// From the YAML's sensors; NaN clears it.
void set(Kind k, float kw);

// Comma lists of kWh per hour, midnight first.
void set_hours(const std::string &imp, const std::string &exp, const std::string &sun);

// "3.40", "12.3", "105"; no sign.
std::string kw_text(float kw);

// One hour's bar, in kWh: up, solar part, down.
struct HourBar {
  float grid{0}, solar{0}, sent{0};
};
HourBar hour_bar(const Feed &f, int i);

// The hourly chart, or the live figures alone.
enum class View : uint8_t { CHART = 0, NOW = 1 };

class PowerApp final : public espn::App {
 public:
  explicit PowerApp(View v = View::CHART) : view_(v) {}
  // Older than this shows gray.
  static constexpr uint32_t kStaleMs = 10 * 60 * 1000;
  // Hours older than this fall back to live.
  static constexpr uint32_t kHoursStaleMs = 30 * 60 * 1000;
  static constexpr int kChartMaxW = 128, kChartMaxH = 48;

  // Power Now takes the unused slot 6
  espn::Display id() const override {
    return this->view_ == View::NOW ? espn::Display::NASCAR : espn::Display::POWER;
  }
  const char *const *hosts() const override;
  void state(JsonObject out, int64_t now) const override;
  espn::AppContent content(int64_t now) const override;
  // Pushed by Home Assistant; never reads.
  uint32_t poll_ms(int64_t /*now*/) const override { return 3600000; }
  bool request(int64_t /*now*/, espn::AppRequest & /*out*/) override { return false; }
  void apply(bool /*ok*/, int64_t /*now*/) override {}
  void frame(int w, int h, int64_t now, espn::AppFrame &out) const override;
  uint32_t redraw_ms() const override { return 2000; }

  bool chart_ready() const;
  // The chart's 2-bit bitmap, w by h.
  const uint8_t *chart(int w, int h) const;

 private:
  bool fresh_(Kind k) const;
  std::string ticker_() const;
  void live_(int w, int h, espn::AppFrame &out) const;
  void bars_(int w, int h, espn::AppFrame &out) const;

  // Two buffers: a new chart, a new address
  mutable uint8_t buf_[2][kChartMaxW * kChartMaxH / 4]{};
  mutable uint8_t cur_{0};
  View view_{View::CHART};
  mutable uint32_t drawn_key_{0};
};

}  // namespace homepower
