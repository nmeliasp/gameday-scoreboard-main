// Home Assistant alerts that take over the panel; pure.
#pragma once

#include <cstdint>
#include <string>

#include "apps.h"

namespace homealert {

// The alarm panel's state, as shown.
enum class Alarm : uint8_t { NONE = 0, ARMING, ARMED, ENTRY, TRIGGERED };

// A timed alert on top of the alarm.
enum class Pop : uint8_t { NONE = 0, DOORBELL, INFO };

struct State {
  Alarm alarm{Alarm::NONE};
  std::string detail;  // what tripped the alarm
  Pop pop{Pop::NONE};
  std::string title, message;
  uint32_t pop_ms{0}, pop_for_ms{0};
  uint32_t gen{0};  // bumps on each change
};

inline State &state() {
  static State s;
  return s;
}

// Home Assistant's alarm_control_panel state.
void set_alarm(const std::string &ha_state);
// Names what tripped it; cleared with the alarm.
void set_detail(const std::string &text);
void doorbell(uint32_t secs);
void show(const std::string &title, const std::string &message, uint32_t secs);
void clear_pop();

// A timed alert still up at now.
bool pop_up(uint32_t now);
// Anything to take the panel for.
bool takeover(uint32_t now);

class AlertApp final : public espn::App {
 public:
  // Alerts take the unused slot 5
  espn::Display id() const override { return espn::Display::GOLF; }
  const char *const *hosts() const override;
  espn::AppContent content(int64_t now) const override;
  bool busy(int64_t now) const override;
  // Pushed by Home Assistant; never reads.
  uint32_t poll_ms(int64_t /*now*/) const override { return 3600000; }
  bool request(int64_t /*now*/, espn::AppRequest & /*out*/) override { return false; }
  void apply(bool /*ok*/, int64_t /*now*/) override {}
  void frame(int w, int h, int64_t now, espn::AppFrame &out) const override;
  uint32_t redraw_ms() const override { return 500; }
};

}  // namespace homealert
