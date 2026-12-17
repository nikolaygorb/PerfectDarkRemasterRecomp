// frame_rate.h - The frame-rate cap (pdr_target_fps).
#pragma once

#include <cstdint>

namespace pdr::timing
{
  constexpr int32_t kMinFps = 30; // the game clock counts at most four 60 Hz frames a frame
  constexpr int32_t kConsoleFps = 60;
  constexpr int32_t kMaxFps = 240; // the game's shortest unit of time

  void InitializeFrameRate(); // after the settings are loaded and the GPU plugin is up
  void PaceFrame();           // once per pass of the main loop
} // namespace pdr::timing
