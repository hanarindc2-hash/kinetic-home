#pragma once
#include "../rail/rail_types.hpp"

namespace LockControl {
bool requestRelease(RailState state);
// 매 샘플에서 fault를 먼저 검사한다. 전환 중에만 두 접점 모두 열릴 수 있다.
const char *fault(const RailModule &rail, uint32_t now);
bool confirmed(const RailModule &rail, uint32_t now);
}
