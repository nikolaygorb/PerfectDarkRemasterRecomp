#include "single_pass.h"

#include <cstdlib>
#include <string>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "../game_cvars.h"
#include "../guest/memory.h"

REX_EXTERN(__imp__sub_8233A640); // D3D BeginTiling(device, flags, count, rects, clear colour, f1 z, stencil)

namespace
{
  // The GPU plugin's flags, by name (they live in its module); empty when it has none.
  double FlagNumber(const char *name)
  {
    return std::strtod(rex::cvar::GetFlagByName(name).c_str(), nullptr);
  }

  bool FlagOn(const char *name)
  {
    const auto value = rex::cvar::GetFlagByName(name);
    return value == "true" || value == "1";
  }

  bool FlagChosen(const char *name)
  {
    const auto value = rex::cvar::GetFlagByName(name);
    return !value.empty() && value != "off";
  }
} // namespace

namespace pdr::render
{
  bool SinglePass()
  {
    static const bool single = []
    {
      const auto &mode = REXCVAR_GET(pdr_render_single_pass);
      if (mode != "auto")
        return mode == "on";
      return FlagChosen("native_temporal_upscaler") || FlagChosen("native_frame_generation") ||
             FlagOn("native_scene_frames");
    }();
    return single;
  }

  void ConfigureSinglePass()
  {
    if (!SinglePass())
      return;
    REXLOG_INFO("Single pass: 1280x720 without predicated tiling or MSAA");
    const double native = FlagNumber("native_resolution_scale");
    const double scale = native > 0 ? native : FlagNumber("resolution_scale");
    if (scale < 1.5 && rex::cvar::SetFlagByName("native_resolution_scale", "1.5"))
      REXLOG_INFO("Single pass: native_resolution_scale {} -> 1.5 (the 1080p output)", scale);
  }
} // namespace pdr::render

// BeginTiling: the strips' union as one rectangle (D3DRECT x1 y1 x2 y2, top to bottom).
REX_HOOK_RAW(sub_8233A640)
{
  if (pdr::render::SinglePass() && ctx.r5.u32 > 1)
  {
    const uint32_t rects = ctx.r6.u32;
    const uint32_t last = rects + (ctx.r5.u32 - 1) * 16;
    guest::Store32(base, rects + 12, guest::Load32(base, last + 12));
    ctx.r5.u64 = 1;
  }
  __imp__sub_8233A640(ctx, base);
}

// These small in-function changes are emitted by patches.toml on codegen.

// sub_82262940, after XGetVideoMode; true takes the 1280x720 branch.
bool PdrSinglePassVideoMode()
{
  return pdr::render::SinglePass();
}

// sub_82260F88, before the renderer's colour and depth surfaces are made: height = the back
// buffer's, surface_height = one strip's (32-aligned), msaa = D3DMULTISAMPLE_* (720p: 4 samples).
void PdrSinglePassSurfaces(PPCRegister &height, PPCRegister &surface_height, PPCRegister &msaa)
{
  if (!pdr::render::SinglePass())
    return;
  surface_height.u64 = (height.u32 + 31) & ~31u;
  msaa.u64 = 0;
}

// sub_82263210, the frame's tile count (the light glares' queries get a slot per tile).
void PdrSinglePassTileCount(PPCRegister &count)
{
  if (pdr::render::SinglePass())
    count.u64 = 1;
}
