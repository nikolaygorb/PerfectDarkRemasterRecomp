// pd_artifact_query_visible (0x82267468) is 4J's GetData on a light glare's occlusion query:
// 1 visible, 0 occluded, -1 not ready yet (-2 never issued). The glares read the queries of three
// frames ago (each glare sample has one from before the first-person gun, the scene's depth, and
// one from after it, the gun's own depth) and take "not ready" as hidden. On the 360 the GPU is
// never that far behind; here the host GPU can be, so with occlusion_query = async or strict
// (which never guess) a slow result hid every glare. A pending result is waited for, so the
// render thread stays at most three frames ahead of the host GPU. With the default fast mode
// results are always ready and nothing waits.
#include <chrono>
#include <thread>

#include <rex/hook.h>

#include "../game/functions.h"
#include "../game_cvars.h"

namespace
{
  constexpr int32_t kNotReady = -1;

  // After a wait runs out the GPU is far behind (loading, a stall); stop waiting for a while
  // instead of losing a full timeout on every glare.
  constexpr std::chrono::milliseconds kBackoff{250};

  std::chrono::steady_clock::time_point g_no_wait_until;

  // Asks again, yielding in between, until the result is ready or the time is up.
  void WaitForResult(PPCContext &ctx, uint8_t *base, uint64_t pool, uint64_t query)
  {
    const auto now = std::chrono::steady_clock::now();
    if (now < g_no_wait_until)
      return;
    const auto deadline = now + std::chrono::milliseconds(REXCVAR_GET(pdr_glare_query_wait_ms));
    do
    {
      std::this_thread::yield();
      ctx.r3.u64 = pool;
      ctx.r4.u64 = query;
      __imp__pd_artifact_query_visible(ctx, base);
      if (ctx.r3.s32 != kNotReady)
        return;
    } while (std::chrono::steady_clock::now() < deadline);
    g_no_wait_until = std::chrono::steady_clock::now() + kBackoff;
  }
} // namespace

REX_HOOK_RAW(pd_artifact_query_visible)
{
  const uint64_t pool = ctx.r3.u64;
  const uint64_t query = ctx.r4.u64;
  __imp__pd_artifact_query_visible(ctx, base);
  if (ctx.r3.s32 == kNotReady && REXCVAR_GET(pdr_glare_query_wait_ms) > 0)
    WaitForResult(ctx, base, pool, query);
}
