#include "fireworks_view.h"

#include "esphome/core/defines.h"

#ifdef USE_LVGL

#include <esp_heap_caps.h>

#include <new>

#include "esphome/components/lvgl/lvgl_esphome.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include "app_alert.h"
#include "fireworks.h"

namespace esphome::gameday {

namespace {

const char *const TAG = "gameday.fireworks";
constexpr uint32_t kWordsInMs = 1200;

struct View {
  lv_obj_t *canvas{nullptr};
  lv_timer_t *timer{nullptr};
  uint16_t *buf{nullptr};
  uint8_t *glow{nullptr};
  int16_t w{0}, h{0};
  ::fireworks::Show show;
  uint32_t t0{0}, prev{0}, ms{0};
  bool on{false}, hidden{false};
};

View *view = nullptr;

// Alarm and doorbell screens outrank fireworks
bool alert_wins() {
  const ::homealert::State &a = ::homealert::state();
  if (a.alarm == ::homealert::Alarm::TRIGGERED || a.alarm == ::homealert::Alarm::ENTRY ||
      a.alarm == ::homealert::Alarm::ARMING)
    return true;
  return a.pop == ::homealert::Pop::DOORBELL && ::homealert::pop_up(millis());
}

void finish() {
  View &v = *view;
  if (!v.on)
    return;
  v.on = false;
  lv_timer_pause(v.timer);
  lv_obj_add_flag(v.canvas, LV_OBJ_FLAG_HIDDEN);
  lv_obj_invalidate(lv_screen_active());
  ESP_LOGI(TAG, "Fireworks done");
}

void tick(lv_timer_t *) {
  View &v = *view;
  if (!v.on)
    return;
  const uint32_t now = millis();
  if (now - v.t0 >= v.ms) {
    finish();
    return;
  }
  ::fireworks::step(v.show, (now - v.prev) / 1000.0f);
  v.prev = now;
  const bool hide = alert_wins();
  if (hide != v.hidden) {
    v.hidden = hide;
    if (hide)
      lv_obj_add_flag(v.canvas, LV_OBJ_FLAG_HIDDEN);
    else
      lv_obj_remove_flag(v.canvas, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(lv_screen_active());
  }
  if (hide)
    return;
  ::fireworks::render(v.show, v.buf, (now - v.t0) / (float) kWordsInMs);
  lv_obj_invalidate(v.canvas);
}

bool ensure(int w, int h) {
  if (view == nullptr) {
    void *mem = heap_caps_calloc(1, sizeof(View), MALLOC_CAP_SPIRAM);
    if (mem == nullptr)
      return false;
    view = new (mem) View();
  }
  View &v = *view;
  if (v.buf != nullptr && (v.w != w || v.h != h)) {
    heap_caps_free(v.buf);
    heap_caps_free(v.glow);
    v.buf = nullptr;
    v.glow = nullptr;
  }
  if (v.buf == nullptr) {
    v.buf = (uint16_t *) heap_caps_malloc((size_t) w * h * 2, MALLOC_CAP_SPIRAM);
    v.glow = (uint8_t *) heap_caps_malloc((size_t) w * h * 3, MALLOC_CAP_SPIRAM);
    if (v.buf == nullptr || v.glow == nullptr)
      return false;
    v.w = (int16_t) w;
    v.h = (int16_t) h;
    if (v.canvas != nullptr)
      lv_canvas_set_buffer(v.canvas, v.buf, w, h, LV_COLOR_FORMAT_RGB565);
  }
  if (v.canvas == nullptr) {
    // The top layer sits over every screen
    v.canvas = lv_canvas_create(lv_layer_top());
    lv_obj_remove_flag(v.canvas, (lv_obj_flag_t) (LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    lv_canvas_set_buffer(v.canvas, v.buf, w, h, LV_COLOR_FORMAT_RGB565);
    lv_obj_add_flag(v.canvas, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_set_pos(v.canvas, 0, 0);
  lv_obj_set_size(v.canvas, w, h);
  if (v.timer == nullptr) {
    v.timer = lv_timer_create(tick, ::fireworks::kStepMs, nullptr);
    lv_timer_pause(v.timer);
  }
  return true;
}

}  // namespace

bool fireworks_play(const std::string &title, const std::string &message, uint32_t secs) {
  lv_display_t *d = lv_display_get_default();
  if (d == nullptr)
    return false;
  const int w = lv_display_get_horizontal_resolution(d), h = lv_display_get_vertical_resolution(d);
  if (w < 32 || h < 32 || w > 256 || h > 128 || !ensure(w, h)) {
    ESP_LOGW(TAG, "Fireworks: no room for %dx%d", w, h);
    return false;
  }
  View &v = *view;
  ::fireworks::begin(v.show, w, h, v.glow, random_uint32(), title.c_str(), message.c_str());
  v.t0 = v.prev = millis();
  v.ms = (secs > 0 ? secs : 60) * 1000u;
  v.hidden = false;
  ::fireworks::render(v.show, v.buf, 0);
  lv_obj_remove_flag(v.canvas, LV_OBJ_FLAG_HIDDEN);
  lv_obj_invalidate(v.canvas);
  v.on = true;
  lv_timer_resume(v.timer);
  lv_timer_reset(v.timer);
  ESP_LOGI(TAG, "Fireworks for %u s at %dx%d", (unsigned) (v.ms / 1000), w, h);
  return true;
}

void fireworks_stop() {
  if (view != nullptr)
    finish();
}

bool fireworks_playing() { return view != nullptr && view->on; }

}  // namespace esphome::gameday

#else

namespace esphome::gameday {
bool fireworks_play(const std::string &, const std::string &, uint32_t) { return false; }
void fireworks_stop() {}
bool fireworks_playing() { return false; }
}  // namespace esphome::gameday

#endif  // USE_LVGL
