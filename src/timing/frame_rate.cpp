#include "frame_rate.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>

#include <rex/cvar.h>

#include "../game_cvars.h"

namespace
{
  int32_t TargetFps()
  {
    return std::clamp(REXCVAR_GET(pdr_target_fps), pdr::timing::kMinFps, pdr::timing::kMaxFps);
  }

  void UpdateVblankRate()
  {
    rex::cvar::SetFlagByName("guest_vblank_rate", std::to_string(TargetFps()));
  }
} // namespace

namespace pdr::timing
{
  void InitializeFrameRate()
  {
    rex::cvar::RegisterChangeCallback("pdr_target_fps", [](auto, auto) { UpdateVblankRate(); });
    UpdateVblankRate();
  }

  void PaceFrame()
  {
    using Clock = std::chrono::steady_clock;
    static Clock::time_point last;

    // With vsync the guest's vblank sets the rate, but a loading level presents nothing and waits
    // for none. Passes shorter than one 240 Hz tick would wrap the game's unsigned clock: it would
    // skip 90 seconds.
    const int32_t fps = rex::cvar::Query<bool>("vsync") ? kMaxFps : TargetFps();
    const auto period = std::chrono::duration<double>(1.0 / fps);
    const auto target = last + std::chrono::duration_cast<Clock::duration>(period);
    // Spun, as a sleep can overshoot.
    constexpr auto kSpin = std::chrono::milliseconds(1);
    if (Clock::now() + kSpin < target)
      std::this_thread::sleep_until(target - kSpin);
    while (Clock::now() < target)
      std::this_thread::yield();
    last = Clock::now();
  }
} // namespace pdr::timing
