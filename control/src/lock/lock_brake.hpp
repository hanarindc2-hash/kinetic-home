#pragma once
#include "../rail/rail_types.hpp"

namespace RailBrake {
void init();
void setRelease(bool release);
void sample(RailModule &rail, uint32_t now);
}
