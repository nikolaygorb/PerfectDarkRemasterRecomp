#include <rex/logging.h>

#include "../game/functions.h"
#include "../game_cvars.h"
#include "../guest/memory.h"

namespace
{
  constexpr uint32_t kTitleMode = 0x825EC20C;     // current mode
  constexpr uint32_t kTitleNextMode = 0x825EC210; // requested mode, -1 for none
  constexpr uint32_t kTitleDelay = 0x825EC214;    // ticks until the pending mode starts
  constexpr uint32_t kTitlePending = 0x825EC218;  // mode to start after the delay, -1 for none
  constexpr uint32_t kTitleTimer = 0x8264983C;    // ticks of 60 Hz in the current mode

  constexpr int32_t kModeLegal = 0;
  constexpr int32_t kModeCheckControllers = 1;
  constexpr int32_t kModeRareLogo = 5;
  constexpr int32_t kModeSkip = 6; // starts the menu stage
  constexpr int32_t kLegalTicks = 180;

  int32_t g_logged_mode = -2;
} // namespace

REX_HOOK_RAW(pd_title_tick)
{
  const int32_t mode = int32_t(guest::Load32(base, kTitleMode));
  const int32_t next = int32_t(guest::Load32(base, kTitleNextMode));
  if (REXCVAR_GET(pdr_skip_intro))
  {
    if (mode != g_logged_mode)
    {
      g_logged_mode = mode;
      REXLOG_INFO("pdr_skip_intro: title mode {} (next {})", mode, next);
    }
    // No new request this tick and the delay runs out now: the pending mode starts in it.
    if (mode == kModeCheckControllers && next < 0 &&
        int32_t(guest::Load32(base, kTitlePending)) == kModeRareLogo &&
        int32_t(guest::Load32(base, kTitleDelay)) == 1)
    {
      guest::Store32(base, kTitlePending, uint32_t(kModeSkip));
      REXLOG_INFO("pdr_skip_intro: Rare and Perfect Dark logos skipped, starting the menu");
    }
    if (mode == kModeLegal && int32_t(guest::Load32(base, kTitleTimer)) < kLegalTicks)
      guest::Store32(base, kTitleTimer, uint32_t(kLegalTicks));
  }
  __imp__pd_title_tick(ctx, base);
}
