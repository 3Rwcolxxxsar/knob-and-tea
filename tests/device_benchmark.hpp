#pragma once
#include "../main/tea_state.hpp"
#include <cstdint>

bool tea_benchmark_step(tea::State &state);
void tea_benchmark_rendered(int64_t microseconds);
