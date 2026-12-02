// Game speed independent of the frame rate.
//
// The game clock counts 46.875 MHz ticks, like the N64's CPU counter, and
// clamps each frame's time to between one and four 60 Hz frames. The floor of one frame
// made the console's vblank the only thing keeping the speed right: every pass of the main
// loop advanced the game by 1/60 s, so without vsync the game ran at fps / 60 of its speed.

#include <algorithm>
#include <chrono>
#include <thread>

#include <rex/hook.h>

#include "../game/g_vars.h"
#include "../game_cvars.h"
#include "../guest/memory.h"

REX_EXTERN(__imp__sub_8214D6C8);

namespace
{
  using namespace pd::g_vars;
  using Clock = std::chrono::steady_clock;

  constexpr double kClockTicksPerFrame60 = 781250.0;
  constexpr double kClockTicksPerFrame240 = 195312.5;
  constexpr uint32_t kWholeTicksPerFrame240 = 195312; // as the game divides

  // lv_tick runs on the same thread as sub_8214D6C8, right after it.
  float g_update_scale = 1.0f;

  // Sleeps until a frame at pdr_max_logic_hz is over; the last millisecond is spun, as a
  // sleep can overshoot.
  void WaitForNextFrame()
  {
    static Clock::time_point last;
    const auto period = std::chrono::duration<double>(1.0 / REXCVAR_GET(pdr_max_logic_hz));
    const auto target = last + std::chrono::duration_cast<Clock::duration>(period);
    constexpr auto kSpin = std::chrono::milliseconds(1);
    if (Clock::now() + kSpin < target)
      std::this_thread::sleep_until(target - kSpin);
    while (Clock::now() < target)
      std::this_thread::yield();
    last = Clock::now();
  }

  // After a normal pass of sub_8214D6C8 (which leaves mininc60 at 1; the paused and reset
  // passes leave it at 0).
  void ApplyExactFrameTime(uint8_t *base)
  {
    const uint32_t g = kAddress;
    uint32_t frames240 = guest::Load32(base, g + kDiffFrame240);
    if (frames240 == 0)
    {
      // Short frame: count one tick and take it from the remainder.
      frames240 = 1;
      guest::Store32(base, g + kDiffFrame240, 1);
      guest::Store32(base, g + kLostFrameTime240,
                     guest::Load32(base, g + kLostFrameTime240) - kWholeTicksPerFrame240);
      for (uint32_t sum : {kThisFrame240, kTotalFrames240})
        guest::Store32(base, g + sum, guest::Load32(base, g + sum) + 1);
    }

    const double ticks = guest::Load32(base, g + kThisFrameTicks);
    const double exact240 = ticks / kClockTicksPerFrame240;
    const auto exact60 = float(ticks / kClockTicksPerFrame60);
    guest::StoreFloat(base, g + kDiffFrame60F, exact60);
    guest::StoreFloat(base, g + kDiffFrame60FReal, exact60);
    guest::StoreFloat(base, g + kDiffFrame240F, float(exact240));
    guest::StoreFloat(base, g + kDiffFrame240FReal, float(exact240));
    g_update_scale = float(std::clamp(exact240 / frames240, 0.25, 4.0));
  }
} // namespace

REX_HOOK_RAW(sub_8214D6C8)
{
  g_update_scale = 1.0f;
  WaitForNextFrame();
  guest::Store32(base, kAddress + kMinInc60, 0);
  __imp__sub_8214D6C8(ctx, base);
  if (guest::Load32(base, kAddress + kMinInc60) == 1)
    ApplyExactFrameTime(base);
}

// These small in-function changes are emitted by patches.toml on codegen.

// sub_8224FB60, before the floor of one 60 Hz frame; true skips it.
bool PdrClockFloor()
{
  return true;
}

// lv_tick, before it stores lvupdate240f and lvupdate60freal (f0 = ticks / 4).
void PdrLvUpdateExact(PPCRegister &update)
{
  update.f64 *= g_update_scale;
}
