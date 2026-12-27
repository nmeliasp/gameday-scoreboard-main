// The Power display (app_power.h).
#include "app_power.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "board_layout.h"

namespace homepower {

using espn::AppAlign;
using espn::AppFrame;
using esphome::gameday::BoardFont;

namespace {

const uint32_t kLabel = 0xA0A0A0, kStale = 0x707070;
const uint32_t kSun = 0xFFC800, kHome = 0x78C8FF, kExport = 0x3DDC84, kImport = 0xFF5A4A;
// The energy dashboard's colors
const uint32_t kGridBar = 0x4A90E2, kSunBar = 0xF5A623, kSentBar = 0x8E5CE0;
const uint32_t kAxis = 0x303030, kTick = 0x181818;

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

void fill(AppFrame &f, int x, int y, int w, int h, uint32_t c) {
  if (w > 0 && h > 0)
    f.fills.push_back(espn::AppFill{(int16_t) x, (int16_t) y, (int16_t) w, (int16_t) h, c});
}

// A 5-wide triangle, pointing up or down.
void arrow(AppFrame &f, int x, int y, bool up, uint32_t c) {
  for (int r = 0; r < 3; r++) {
    const int half = up ? r : 2 - r;
    fill(f, x + 2 - half, y + 1 + r, 2 * half + 1, 1, c);
  }
}

int parse_list(const std::string &s, float *out) {
  int n = 0;
  const char *p = s.c_str();
  while (*p != '\0' && n < kHours) {
    char *end = nullptr;
    const float v = strtof(p, &end);
    if (end == p)
      break;
    out[n++] = std::isfinite(v) && v > 0 ? v : 0;
    p = end;
    while (*p == ',' || *p == ' ')
      p++;
  }
  return n;
}


std::string kwh_text(float v) {
  char buf[12];
  snprintf(buf, sizeof buf, v < 100.0f ? "%.1f" : "%.0f", v);
  return buf;
}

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

void set_hours(const std::string &imp, const std::string &exp, const std::string &sun) {
  Feed &f = feed();
  float a[kHours]{}, b[kHours]{}, c[kHours]{};
  const int na = parse_list(imp, a), nb = parse_list(exp, b), nc = parse_list(sun, c);
  const int n = std::max(na, std::max(nb, nc));
  memcpy(f.imp, a, sizeof a);
  memcpy(f.exp, b, sizeof b);
  memcpy(f.sun, c, sizeof c);
  f.hours = (uint8_t) n;
  f.hours_ms = espn::app_ms();
  f.gen++;
}

HourBar hour_bar(const Feed &f, int i) {
  HourBar b;
  if (i < 0 || i >= f.hours)
    return b;
  b.grid = f.imp[i];
  b.sent = f.exp[i];
  // Solar used at home: made less sent
  b.solar = std::fmax(f.sun[i] - f.exp[i], 0.0f);
  return b;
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

bool PowerApp::chart_ready() const {
  const Feed &f = feed();
  return f.hours > 0 && (uint32_t) (espn::app_ms() - f.hours_ms) < kHoursStaleMs;
}

espn::AppContent PowerApp::content(int64_t /*now*/) const {
  const Feed &f = feed();
  if (f.hours > 0)
    return espn::AppContent::READY;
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
  out["hours"] = f.hours;
}

std::string PowerApp::ticker_() const {
  const Feed &f = feed();
  std::string s;
  auto part = [&s](const std::string &t) {
    if (!s.empty())
      s += "  \xC2\xB7  ";
    s += t;
  };
  if (this->view_ == View::CHART && this->chart_ready()) {
    float imp = 0, exp = 0, sun = 0;
    for (int i = 0; i < f.hours; i++) {
      imp += f.imp[i];
      exp += f.exp[i];
      sun += f.sun[i];
    }
    part("Today: solar " + kwh_text(sun) + " kWh, imported " + kwh_text(imp) + " kWh, exported " + kwh_text(exp) +
         " kWh");
  }
  if (f.has[0])
    part("Solar now " + kw_text(f.v[0]) + " kW");
  if (f.has[1])
    part("Home using " + kw_text(f.v[1]) + " kW");
  if (f.has[2]) {
    const float g = f.v[2];
    if (std::fabs(g) < 0.005f)
      part("Grid: even");
    else
      part(std::string(g < 0 ? "Exporting " : "Importing ") + kw_text(g) + " kW " + (g < 0 ? "to" : "from") + " the grid");
  }
  return s;
}

// Bar i's left edge and width in w.
static void bar_span(int i, int w, int &x, int &bw) {
  x = i * w / kHours;
  const int pitch = w / kHours;
  // Even widths; narrow panels may touch
  bw = pitch >= 3 ? pitch - 1 : 2;
}

const uint8_t *PowerApp::chart(int w, int h) const {
  const Feed &f = feed();
  w = std::min(w, kChartMaxW);
  h = std::min(h, kChartMaxH);
  uint8_t *b = this->buf_[this->cur_ ^ 1];
  memset(b, 0, sizeof this->buf_[0]);
  float up = 0.5f, down = 0.0f;
  for (int i = 0; i < f.hours; i++) {
    const HourBar hb = hour_bar(f, i);
    up = std::fmax(up, hb.grid + hb.solar);
    down = std::fmax(down, hb.sent);
  }
  const float per = (float) (h - 1) / (up + down);
  const int zero = (int) lroundf(up * per);
  auto put = [&](int x, int y, uint8_t v) {
    if (x < 0 || x >= w || y < 0 || y >= h)
      return;
    const int i = y * w + x;
    b[i / 4] |= (uint8_t) (v << (2 * (i % 4)));
  };
  for (int i = 0; i < f.hours; i++) {
    const HourBar hb = hour_bar(f, i);
    int x, bw;
    bar_span(i, w, x, bw);
    // Solar on the line, grid above it
    const int s = (int) lroundf(hb.solar * per), g = (int) lroundf((hb.grid + hb.solar) * per) - s;
    const int d = (int) lroundf(hb.sent * per);
    for (int k = 0; k < bw; k++) {
      for (int r = 0; r < s; r++)
        put(x + k, zero - 1 - r, 2);
      for (int r = 0; r < g; r++)
        put(x + k, zero - 1 - s - r, 1);
      for (int r = 0; r < d; r++)
        put(x + k, zero + 1 + r, 3);
    }
  }
  this->cur_ ^= 1;
  return b;
}

void PowerApp::live_(int w, int h, AppFrame &out) const {
  const Feed &f = feed();
  const float g = f.v[2];
  const bool exporting = f.has[2] && g < 0;
  const bool even = f.has[2] && std::fabs(g) < 0.005f;
  const uint32_t net_ink = !this->fresh_(Kind::GRID) ? kStale : exporting ? kExport : kImport;
  const char *net_word = !f.has[2] ? "" : even ? "EVEN" : exporting ? "EXPORTING" : "IMPORTING";
  auto value = [&](int i) -> std::string { return f.has[i] ? kw_text(f.v[i]) : std::string("--"); };
  auto color = [&](int i, uint32_t c) -> uint32_t { return this->fresh_((Kind) i) ? c : kStale; };
  // Bars share one scale: the larger of the two
  const float top = std::fmax(std::fmax(f.has[0] ? f.v[0] : 0, f.has[1] ? f.v[1] : 0), 0.1f);
  auto bar = [&](int x, int y, int bw, int i, uint32_t c) {
    fill(out, x, y, bw, 2, 0x202020);
    if (f.has[i])
      fill(out, x, y, (int) lroundf(bw * std::fmin(std::fmax(f.v[i], 0.0f) / top, 1.0f)), 2, color(i, c));
  };
  // Solar and home rows, each with its bar
  const int cw = w >= 128 ? 62 : w;
  add(out, 0, 2, 30, BoardFont::S8, AppAlign::LEFT, kLabel, "SOLAR");
  add(out, 30, 0, cw - 30, BoardFont::S12, AppAlign::RIGHT, color(0, kSun), value(0));
  bar(0, 12, cw, 0, kSun);
  add(out, 0, 16, 30, BoardFont::S8, AppAlign::LEFT, kLabel, "HOME");
  add(out, 30, 14, cw - 30, BoardFont::S12, AppAlign::RIGHT, color(1, kHome), value(1));
  bar(0, 26, cw, 1, kHome);
  const std::string net = f.has[2] ? kw_text(g) : std::string("--");
  if (w >= 128) {
    // The net, big, on the right
    const int x = 66, nw = w - 66;
    add(out, x, 2, nw, BoardFont::S8, AppAlign::CENTER, kLabel, "NET kW");
    add(out, x, 12, nw, BoardFont::S24, AppAlign::CENTER, net_ink, net);
    add(out, x, 38, nw, BoardFont::S8, AppAlign::CENTER, net_ink, net_word);
    return;
  }
  (void) h;
  // Word on its own line, then the net
  add(out, 0, 29, w, BoardFont::S8, AppAlign::LEFT, net_ink, net_word);
  add(out, 0, 41, 26, BoardFont::S8, AppAlign::LEFT, kLabel, "NET");
  add(out, 26, 36, w - 26, BoardFont::S16, AppAlign::RIGHT, net_ink, net);
}

void PowerApp::bars_(int w, int h, AppFrame &out) const {
  const Feed &f = feed();
  float imp = 0, sun = 0;
  for (int i = 0; i < f.hours; i++) {
    imp += f.imp[i];
    sun += f.sun[i];
  }
  // Today's totals, as the widget shows
  const int half = w / 2;
  arrow(out, 0, 1, false, kGridBar);
  add(out, 7, 0, half - 7, BoardFont::S8, AppAlign::LEFT, kGridBar, kwh_text(imp));
  arrow(out, half, 1, true, kSunBar);
  add(out, half + 7, 0, half - 7, BoardFont::S8, AppAlign::LEFT, kSunBar, kwh_text(sun));
  if (w >= 128)
    add(out, w - 30, 0, 30, BoardFont::S8, AppAlign::RIGHT, kLabel, "kWh");
  const int top = 9;
  const int ch = std::min(h - top, kChartMaxH), cw = std::min(w, kChartMaxW);
  if (ch < 8)
    return;
  // Zero line and 6-hour ticks under the bars
  float up = 0.5f, down = 0.0f;
  for (int i = 0; i < f.hours; i++) {
    const HourBar hb = hour_bar(f, i);
    up = std::fmax(up, hb.grid + hb.solar);
    down = std::fmax(down, hb.sent);
  }
  const int zero = (int) lroundf(up * (float) (ch - 1) / (up + down));
  for (int t = 6; t < kHours; t += 6) {
    int x, bw;
    bar_span(t, cw, x, bw);
    fill(out, x - 1, top, 1, ch, kTick);
  }
  fill(out, 0, top + zero, cw, 1, kAxis);
  const uint32_t key = f.gen * 2654435761u ^ (uint32_t) (cw << 8 | ch);
  if (key != this->drawn_key_) {
    this->chart(cw, ch);
    this->drawn_key_ = key;
  }
  espn::AppArt a;
  a.x = 0;
  a.y = (int16_t) top;
  a.w = (uint8_t) cw;
  a.h = (uint8_t) ch;
  a.bits = this->buf_[this->cur_];
  a.ink[0] = kGridBar;
  a.ink[1] = kSunBar;
  a.ink[2] = kSentBar;
  out.art.push_back(a);
}

void PowerApp::frame(int w, int h, int64_t /*now*/, AppFrame &out) const {
  const Feed &f = feed();
  const bool live = f.has[0] || f.has[1] || f.has[2];
  if (!live && (this->view_ == View::NOW || !this->chart_ready())) {
    out.message = "Waiting for Home Assistant";
    out.ticker = "Power: add this panel to Home Assistant to see your solar and home use";
    return;
  }
  if (this->view_ == View::CHART && this->chart_ready())
    this->bars_(w, h, out);
  else
    this->live_(w, h, out);
  out.ticker = this->ticker_();
}

}  // namespace homepower
