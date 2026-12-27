// Where each display joins the firmware; pure, as apps.h is.
#include "apps.h"

#include "app_alert.h"
#include "app_flights.h"
#include "app_power.h"
#include "app_weather.h"

namespace espn {

// One app_register(slots, app_new<...>()) per display.
// F1, Stocks, NASCAR left out on purpose.
void register_apps(AppSlots &slots) {
  app_register(slots, app_new<::flights::FlightsApp>());
  app_register(slots, app_new<::wx::WeatherApp>());
  app_register(slots, app_new<::homepower::PowerApp>(::homepower::View::CHART));
  app_register(slots, app_new<::homepower::PowerApp>(::homepower::View::NOW));
  app_register(slots, app_new<::homealert::AlertApp>());
}

}  // namespace espn
