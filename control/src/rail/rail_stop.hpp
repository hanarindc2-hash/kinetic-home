#pragma once

#include "rail_types.hpp"

namespace RailStop {
void pause(RailModule &rail);
void resume(RailModule &rail);
void stop(RailModule &rail);
void beginVerification(RailModule &rail);
void update(RailModule &rail);
}  // namespace RailStop
