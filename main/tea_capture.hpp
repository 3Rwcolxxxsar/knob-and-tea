#pragma once
#include "esp_err.h"
#include "tea_state.hpp"
#include <cstdint>

// One UART command, "shot", exports a consistent copy of the real Canvas frame.
esp_err_t tea_capture_start(const uint16_t *pixels,int width,int height,const tea::State *state);
