// The Power display (app_power.h).
#include "app_power.h"

#include <cmath>
#include <cstdio>

#include "board_layout.h"

namespace homepower {

using espn::AppAlign;
using espn::AppFrame;
using esphome::gameday::BoardFont;

namespace {

const uint32_t kLabel = 0xA0A0A0, kStale = 0x707070;
const uint32_t kSun = 0xFFC800, kHome = 0x78C8FF, kExport = 0x3DDC84, kImport = 0xFF5A4A;

void add(AppFrame &f, int x, int y, int w, BoardFont font, AppAlign al, uint32_t color, std::string text) {
  espn::AppText t;
  t.x = (int16_t) x;
  t.y = (int16_t) y;
  t.w = (int16_t) w;
  t.font = font;
  t.align = al;
  t.color = color;
  t.text = std::move(text);
  f.texts.push_back(std::move(t));
}

const char *kNames[] = {"SOLAR", "HOME", "GRID"};

}  // namespace

void set(Kind k, float kw) {
  Feed &f = feed();
  const int i = (int) k;
  if (i < 0 || i >= (int) Kind::kCount)
    return;
  if (std::isnan(kw)) {
    f.has[i] = false;
    return;
  }
  f.v[i] = kw;
  f.has[i] = true;
  f.at_ms[i] = espn::app_ms();
}

std::string kw_text(float kw) {
  const float a = std::fabs(kw);
  char buf[12];
  if (a < 10.0f)
    snprintf(buf, sizeof buf, "%.2f", a);
  else if (a < 100.0f)
    snprintf(buf, sizeof buf, "%.1f", a);
  else
    snprintf(buf, sizeof buf, "%.0f", a);
  return buf;
}

const char *const *PowerApp::hosts() const {
  static const char *const kList[] = {nullptr};
  return kList;
}

bool PowerApp::fresh_(Kind k) const {
  const Feed &f = feed();
  const int i = (int) k;
  return f.has[i] && (uint32_t) (espn::app_ms() - f.at_ms[i]) < kStaleMs;
}

espn::AppContent PowerApp::content(int64_t /*now*/) const {
  const Feed &f = feed();
  for (int i = 0; i < (int) Kind::kCount; i++)
    if (f.has[i])
      return espn::AppContent::READY;
  return espn::AppContent::UNREAD;
}

void PowerApp::state(JsonObject out, int64_t /*now*/) const {
  const Feed &f = feed();
  for (int i = 0; i < (int) Kind::kCount; i++) {
    const char *key = i == 0 ? "solar" : i == 1 ? "home" : "grid";
    if (f.has[i])
      out[key] = f.v[i];
    else
      out[key] = nullptr;
  }
  out["fresh"] = this->fresh_(Kind::SOLAR) || this->fresh_(Kind::HOME) || this->fresh_(Kind::GRID);
}

std::string PowerApp::ticker_() const {
  const Feed &f = feed();
  std::string s;
  auto part = [&s](const std::string &t) {
    if (!s.empty())
      s += "  \xC2\xB7  ";
    s += t;
  };
  if (f.has[0])
    part("Solar " + kw_text(f.v[0]) + " kW");
  if (f.has[1])
    part("Home using " + kw_text(f.v[1]) + " kW");
  if (f.has[2]) {
    const float g = f.v[2];
    if (std::fabs(g) < 0.005f)
      part("Grid: even");
    else
      part(std::string(g < 0 ? "Sending " : "Buying ") + kw_text(g) + " kW " + (g < 0 ? "to" : "from") + " the grid");
  }
  return s;
}

void PowerApp::frame(int w, int h, int64_t /*now*/, AppFrame &out) const {
  const Feed &f = feed();
  if (!f.has[0] && !f.has[1] && !f.has[2]) {
    out.message = "Waiting for Home Assistant";
    out.ticker = "Power: add this panel to Home Assistant to see your solar and home use";
    return;
  }
  const float g = f.v[2];
  const bool exporting = f.has[2] && g < 0;
  const uint32_t ink[] = {kSun, kHome, exporting ? kExport : kImport};
  const char *grid_word = !f.has[2] ? "GRID" : exporting ? "SELL" : "BUY";

  auto value = [&](int i) -> std::string { return f.has[i] ? kw_text(f.v[i]) : std::string("--"); };
  auto color = [&](int i) -> uint32_t { return this->fresh_((Kind) i) ? ink[i] : kStale; };

  if (w >= 128) {
    // Three columns: label, big figure, kW
    const int cw = w / 3;
    for (int i = 0; i < 3; i++) {
      const int x = i * cw;
      add(out, x, 4, cw, BoardFont::S8, AppAlign::CENTER, kLabel, i == 2 ? grid_word : kNames[i]);
      add(out, x, 16, cw, BoardFont::S16, AppAlign::CENTER, color(i), value(i));
      add(out, x, 34, cw, BoardFont::S8, AppAlign::CENTER, kLabel, "kW");
    }
    // How much of home use the sun covers
    if (f.has[0] && f.has[1] && f.v[1] > 0.01f && h >= 48) {
      const float r = std::fmin(f.v[0] / f.v[1], 1.0f);
      out.fills.push_back(espn::AppFill{4, 45, (int16_t) (w - 8), 3, 0x202020});
      out.fills.push_back(espn::AppFill{4, 45, (int16_t) ((w - 8) * r), 3, kSun});
    }
  } else {
    // One 64-wide panel: three rows
    const int pitch = h >= 51 ? 17 : 16;
    for (int i = 0; i < 3; i++) {
      const int y = i * pitch;
      add(out, 0, y + 5, 26, BoardFont::S8, AppAlign::LEFT, kLabel, i == 2 ? grid_word : kNames[i]);
      add(out, 26, y, w - 26, BoardFont::S16, AppAlign::RIGHT, color(i), value(i));
    }
  }
  out.ticker = this->ticker_();
}

}  // namespace homepower
