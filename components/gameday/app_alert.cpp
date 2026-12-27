// Home Assistant alerts (app_alert.h).
#include "app_alert.h"

#include <algorithm>
#include <cctype>

#include "board_layout.h"

namespace homealert {

using espn::AppAlign;
using espn::AppFrame;
using esphome::gameday::BoardFont;

namespace {

const uint32_t kRed = 0xFF3030, kAmber = 0xFFB000, kCyan = 0x78C8FF, kGray = 0xA0A0A0, kWhite = 0xFFFFFF;
const uint32_t kMaxPopMs = 10 * 60 * 1000;

void add(AppFrame &f, int y, int w, BoardFont font, uint32_t color, std::string text) {
  espn::AppText t;
  t.x = 0;
  t.y = (int16_t) y;
  t.w = (int16_t) w;
  t.font = font;
  t.align = AppAlign::CENTER;
  t.color = color;
  t.text = std::move(text);
  f.texts.push_back(std::move(t));
}

void fill(AppFrame &f, int x, int y, int w, int h, uint32_t c) {
  if (w > 0 && h > 0)
    f.fills.push_back(espn::AppFill{(int16_t) x, (int16_t) y, (int16_t) w, (int16_t) h, c});
}

// A 12-wide padlock, centered at cx.
void lock(AppFrame &f, int cx, int y, uint32_t c) {
  const int x = cx - 6;
  fill(f, x + 3, y, 6, 1, c);
  fill(f, x + 2, y + 1, 1, 4, c);
  fill(f, x + 9, y + 1, 1, 4, c);
  fill(f, x, y + 5, 12, 8, c);
  fill(f, x + 5, y + 7, 2, 3, 0x000000);
}

std::string upper(std::string s) {
  for (char &ch : s)
    ch = (char) toupper((unsigned char) ch);
  return s;
}

bool blink_on() { return (espn::app_ms() / 500) % 2 == 0; }

void bump() { state().gen++; }

}  // namespace

void set_alarm(const std::string &ha) {
  State &s = state();
  Alarm a = Alarm::NONE;
  if (ha == "arming")
    a = Alarm::ARMING;
  else if (ha == "armed_away")
    a = Alarm::ARMED;
  else if (ha == "pending")
    a = Alarm::ENTRY;
  else if (ha == "triggered")
    a = Alarm::TRIGGERED;
  if (a == s.alarm)
    return;
  s.alarm = a;
  if (a != Alarm::TRIGGERED)
    s.detail.clear();
  bump();
}

void set_detail(const std::string &text) {
  state().detail = text;
  bump();
}

static void pop(Pop p, const std::string &title, const std::string &message, uint32_t secs) {
  State &s = state();
  s.pop = p;
  s.title = title;
  s.message = message;
  s.pop_ms = espn::app_ms();
  s.pop_for_ms = std::min<uint32_t>(secs * 1000u, kMaxPopMs);
  bump();
}

void doorbell(uint32_t secs) { pop(Pop::DOORBELL, "", "", secs); }

void show(const std::string &title, const std::string &message, uint32_t secs) {
  pop(Pop::INFO, title, message, secs);
}

void clear_pop() {
  State &s = state();
  if (s.pop == Pop::NONE)
    return;
  s.pop = Pop::NONE;
  bump();
}

bool pop_up(uint32_t now) {
  const State &s = state();
  return s.pop != Pop::NONE && now - s.pop_ms < s.pop_for_ms;
}

bool takeover(uint32_t now) { return state().alarm != Alarm::NONE || pop_up(now); }

const char *const *AlertApp::hosts() const {
  static const char *const kList[] = {nullptr};
  return kList;
}

espn::AppContent AlertApp::content(int64_t /*now*/) const {
  return takeover(espn::app_ms()) ? espn::AppContent::READY : espn::AppContent::UNREAD;
}

bool AlertApp::busy(int64_t /*now*/) const { return takeover(espn::app_ms()); }

void AlertApp::frame(int w, int h, int64_t /*now*/, AppFrame &out) const {
  const State &s = homealert::state();
  const uint32_t now = espn::app_ms();
  // A triggered alarm outranks a pop
  if (s.alarm == Alarm::TRIGGERED) {
    const bool on = blink_on();
    if (on)
      fill(out, 0, 0, w, h, kRed);
    add(out, 6, w, BoardFont::S24, on ? kWhite : kRed, "ALARM");
    if (!s.detail.empty())
      add(out, 34, w, BoardFont::S8, kWhite, upper(s.detail));
    out.ticker = "Alarm triggered" + (s.detail.empty() ? std::string() : ": " + s.detail);
    return;
  }
  if (pop_up(now)) {
    if (s.pop == Pop::DOORBELL) {
      add(out, 6, w, BoardFont::S16, kGray, "FRONT");
      add(out, 24, w, BoardFont::S24, kCyan, "DOOR");
      out.ticker = "Someone is at the front door";
    } else {
      add(out, 8, w, BoardFont::S16, kWhite, s.title);
      add(out, 30, w, BoardFont::S8, kGray, s.message);
      out.ticker = s.message.empty() ? s.title : s.message;
    }
    return;
  }
  switch (s.alarm) {
    case Alarm::ARMING:
      lock(out, w / 2, 2, kAmber);
      add(out, 18, w, BoardFont::S16, kAmber, "ARMING");
      add(out, 36, w, BoardFont::S8, kGray, "exit delay");
      out.ticker = "Alarm arming, leave now";
      break;
    case Alarm::ARMED:
      lock(out, w / 2, 2, kRed);
      add(out, 18, w, BoardFont::S16, kRed, "ARMED");
      add(out, 34, w, BoardFont::S16, kGray, "AWAY");
      out.ticker = "Alarm armed away";
      break;
    case Alarm::ENTRY:
      if (blink_on())
        lock(out, w / 2, 2, kAmber);
      add(out, 18, w, BoardFont::S16, kAmber, "DISARM");
      add(out, 36, w, BoardFont::S8, kGray, "entry delay");
      out.ticker = "Entry delay: disarm the alarm";
      break;
    default:
      break;
  }
  (void) h;
}

}  // namespace homealert
