// Where the game's display list and 4J's renderer meet the scene producer (scene_probe.h).
#include <rex/hook.h>

#include "../../game/functions.h"
#include "../../game/renderer.h"
#include "scene_probe.h"

REX_EXTERN(__imp__sub_82263210); // 4J: start a frame (the previous one's EndTiling, copy, Swap; BeginTiling)
REX_EXTERN(__imp__sub_8226C400); // 4J: draw the batch's new triangles (batch, device)
REX_EXTERN(__imp__sub_82339D50); // D3D Swap(device, front buffer, ...)

namespace scene = pdr::engine::scene;

// Building the display list: a player's view begins with its HUD's display list.
REX_HOOK_RAW(pd_player_render_hud)
{
  scene::OnBuildView(ctx.r3.u32);
  __imp__pd_player_render_hud(ctx, base);
}

// gun_render, the glares' first occlusion queries: the world is drawn and its depth is still
// there. The gun clears the depth buffer next (a full-screen depth-only draw) and is drawn
// against nothing but itself, so the scene ends here: the SDK keeps the world's depth (camera
// motion), and the gun is drawn after the upscaler, at the output's scale, like the HUD.
REX_HOOK_RAW(pd_zbuf_save_artifact_depths)
{
  scene::OnBuildGun(ctx.r3.u32);
  __imp__pd_zbuf_save_artifact_depths(ctx, base);
}

// The light glares' second occlusion queries, after the first-person gun (gun_render) or in
// lv_render without it: depth-only point draws (colour write mask 0). The scene ends before
// them unless it ended before the gun.
REX_HOOK_RAW(pd_zbuf_save_artifact_depths_late)
{
  scene::OnBuildSceneEnd(ctx.r3.u32);
  __imp__pd_zbuf_save_artifact_depths_late(ctx, base);
}

REX_HOOK_RAW(sub_82263210)
{
  if (scene::Enabled())
    scene::BeforeFrameEnd(pd::renderer::Device(base));
  __imp__sub_82263210(ctx, base);
}

REX_HOOK_RAW(sub_8226C400)
{
  const uint32_t device = ctx.r4.u32;
  __imp__sub_8226C400(ctx, base);
  scene::AfterBatch(device);
}

REX_HOOK_RAW(sub_82339D50)
{
  const uint32_t device = ctx.r3.u32;
  scene::BeforeSwap(device);
  __imp__sub_82339D50(ctx, base);
  scene::OnSwap(device);
}

// These small in-function changes are emitted by patches.toml on codegen.

// sub_822653B8, every display list command it runs (command = its address).
void PdrSceneCommand(PPCRegister &command)
{
  if (scene::Watches(command.u32))
    scene::OnCommand(command.u32);
}

// player_render_hud after the lenses and fades, before the HUD (player0f0baf84 returned).
void PdrPostEndGdl(PPCRegister &gdl)
{
  scene::OnBuildPostEnd(gdl.u32);
}
