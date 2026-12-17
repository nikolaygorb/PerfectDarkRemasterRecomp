#include "aspect.h"

#include <cstdint>

#include <rex/hook.h>
#include <rex/ui/display_aspect.h>

#include "../../game/functions.h"

namespace
{
  namespace aspect = rex::ui::display_aspect;

  constexpr aspect::Ratio kOriginal{16, 9};
  constexpr aspect::Ratio kWidest{32, 9};

  uint32_t followed_generation = 0;
  float narrow_scale = 1.0f;
} // namespace

namespace pdr::ultrawide
{
  void FollowRequest()
  {
    const auto request = aspect::GetRequest();
    if (request.generation == followed_generation)
      return;
    followed_generation = request.generation;
    const auto ratio = aspect::Clamp(request.ratio, kOriginal, kWidest);
    // A screen of nearly 16:9 (1366x768) keeps the game's picture.
    const bool wider = ratio.value() > kOriginal.value() * 1.01;
    narrow_scale = wider ? float(kOriginal.value() / ratio.value()) : 1.0f;
    aspect::SetTitleFrameAspect(wider ? ratio : aspect::Ratio{});
  }

  float NarrowScale() { return narrow_scale; }
} // namespace pdr::ultrawide

// Every view's camera, split screen too, with its culling, aiming and light glares.
REX_HOOK_RAW(pd_player_get_aspect_ratio)
{
  __imp__pd_player_get_aspect_ratio(ctx, base);
  ctx.f1.f64 = float(ctx.f1.f64 / pdr::ultrawide::NarrowScale());
}

// These small in-function changes are emitted by patches.toml on codegen.

// sub_82262940, the height of a 1920 wide video mode. An ultrawide resolution is told as
// 1920 x fewer lines, for which the game would fall back to a 1280x720 back buffer.
void PdrUltrawideVideoMode(PPCRegister &height)
{
  height.u64 = 1080;
}
