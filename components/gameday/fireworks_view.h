// Fireworks canvas over every page
#pragma once

#include <cstdint>
#include <string>

namespace esphome::gameday {

// Plays for secs; title and message on top
bool fireworks_play(const std::string &title, const std::string &message, uint32_t secs);
void fireworks_stop();
bool fireworks_playing();

}  // namespace esphome::gameday
