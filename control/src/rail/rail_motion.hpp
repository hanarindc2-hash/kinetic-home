#pragma once

#include "rail_types.hpp"

namespace RailMotion {
void init(RailModule &rail);
void update(RailModule &rail);
void readCommand(RailModule &rail);
void checkInputs(RailModule &rail, bool force_sample = false);
void enterState(RailModule &rail, RailState state);
void fail(RailModule &rail, const char *reason);
void startMoving(RailModule &rail);
}  // namespace RailMotion
