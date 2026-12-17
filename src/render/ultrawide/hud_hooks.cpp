#include <rex/hook.h>

#include "../../game/functions.h"
#include "../../game/g_vars.h"
#include "../../game/player.h"
#include "../../guest/memory.h"
#include "aspect.h"
#include "layout.h"

REX_EXTERN(sub_8214C770);        // (gdl) -> gdl: the view's viewport and projection
REX_EXTERN(__imp__sub_82156050); // (gdl, line, ..., left, width; f1 half width): a line's black ends
REX_EXTERN(__imp__sub_82178448); // (gdl) -> gdl: crouch indicator
REX_EXTERN(__imp__sub_821999E8); // (gdl) -> gdl: active menu (weapon wheel)
REX_EXTERN(__imp__sub_821C0558); // (gdl, type; f1 fraction) -> gdl: menu background
REX_EXTERN(__imp__sub_821C08D8); // (gdl, type; f1 fraction) -> gdl: menu background, over the models
REX_EXTERN(__imp__sub_821CCBE0); // (gdl) -> gdl: multiplayer status text
REX_EXTERN(__imp__sub_821F5D10); // (gdl) -> gdl: radar
REX_EXTERN(__imp__sub_82236F38); // (gdl, &x, &y, text, ...) -> gdl: text
REX_EXTERN(__imp__sub_8224A348); // (gdl) -> gdl: title screens
REX_EXTERN(__imp__sub_82245930); // (&gdl, position, half size, ...): a sprite
REX_EXTERN(__imp__sub_822BC248); // (notifications, &gdl)

namespace
{
  using namespace pdr::ultrawide;
  using namespace pd::player;

  // The light glares' call of the sprite function: their width already follows the aspect.
  constexpr uint32_t kGlareSprite = 0x82245D48;

  Layout ViewCentre(const uint8_t *base)
  {
    const uint32_t player = pd::g_vars::CurrentPlayer(base);
    const auto left = int16_t(guest::Load16(base, player + kViewLeft));
    const auto width = int16_t(guest::Load16(base, player + kViewWidth));
    return {true, float(left) + float(width) * 0.5f};
  }

  // The black around the IR scanner's eyepieces. A view beside another one keeps it across its own
  // width: only fills at the frame's sides are widened to them.
  Layout Eyepieces(const uint8_t *base)
  {
    const uint32_t player = pd::g_vars::CurrentPlayer(base);
    return guest::Load16(base, player + kViewWidth) == 640 ? ViewCentre(base) : kWholeFrame;
  }

  Layout Crosshair(const uint8_t *base)
  {
    return {true, guest::LoadFloat(base, pd::g_vars::CurrentPlayer(base) + kCrossPos)};
  }

  void Draw(PPCContext &ctx, uint8_t *base, PPCFunc *draw, const Layout &layout)
  {
    const Layout outer = CurrentLayout();
    ctx.r3.u64 = UseLayout(base, ctx.r3.u32, layout);
    draw(ctx, base);
    ctx.r3.u64 = UseLayout(base, ctx.r3.u32, outer);
  }

  void SetViewAspect(PPCContext &ctx, uint8_t *base, float aspect)
  {
    const uint32_t player = pd::g_vars::CurrentPlayer(base);
    guest::StoreFloat(base, player + kAspect, aspect);
    rex::CallFrame call(ctx);
    call.ctx.f1.f64 = guest::LoadFloat(base, player + kFovY);
    call.ctx.f2.f64 = aspect;
    call.ctx.r5.u64 = guest::Load16(base, player + kViewWidth);
    call.ctx.r6.u64 = guest::Load16(base, player + kViewHeight);
    pd_vi_set_fov_aspect_and_size(call, base);
    call.ctx.r3.u64 = ctx.r3.u32;
    sub_8214C770(call, base);
    ctx.r3.u64 = call.ctx.r3.u32;
  }

  // For screens that place 3D models with the view's camera: narrowed, it has to be the 16:9 one.
  void DrawWithOriginalCamera(PPCContext &ctx, uint8_t *base, PPCFunc *draw)
  {
    if (NarrowScale() == 1.0f)
    {
      draw(ctx, base);
      return;
    }
    const float aspect = guest::LoadFloat(base, pd::g_vars::CurrentPlayer(base) + kAspect);
    SetViewAspect(ctx, base, aspect * NarrowScale());
    Draw(ctx, base, draw, ViewCentre(base));
    SetViewAspect(ctx, base, aspect);
  }
} // namespace

REX_HOOK_RAW(pd_lv_render)
{
  FollowRequest();
  __imp__pd_lv_render(ctx, base);
}

REX_HOOK_RAW(sub_8224A348) { Draw(ctx, base, __imp__sub_8224A348, kFrameCentre); }
REX_HOOK_RAW(pd_credits_draw) { DrawWithOriginalCamera(ctx, base, __imp__pd_credits_draw); }

REX_HOOK_RAW(pd_menu_render) { DrawWithOriginalCamera(ctx, base, __imp__pd_menu_render); }
REX_HOOK_RAW(sub_821C0558) { Draw(ctx, base, __imp__sub_821C0558, kWholeFrame); }
REX_HOOK_RAW(sub_821C08D8) { Draw(ctx, base, __imp__sub_821C08D8, kWholeFrame); }

REX_HOOK_RAW(pd_hudmsg_hudmsgs_render) { Draw(ctx, base, __imp__pd_hudmsg_hudmsgs_render, ViewCentre(base)); }
REX_HOOK_RAW(pd_gun_draw_hud) { Draw(ctx, base, __imp__pd_gun_draw_hud, ViewCentre(base)); }
REX_HOOK_RAW(pd_player_render_health_bar) { Draw(ctx, base, __imp__pd_player_render_health_bar, ViewCentre(base)); }
REX_HOOK_RAW(pd_training_render_hud) { Draw(ctx, base, __imp__pd_training_render_hud, ViewCentre(base)); }
REX_HOOK_RAW(pd_view_draw_eyespy_metrics) { Draw(ctx, base, __imp__pd_view_draw_eyespy_metrics, ViewCentre(base)); }
REX_HOOK_RAW(sub_82178448) { Draw(ctx, base, __imp__sub_82178448, ViewCentre(base)); }
REX_HOOK_RAW(sub_821999E8) { Draw(ctx, base, __imp__sub_821999E8, ViewCentre(base)); }
REX_HOOK_RAW(sub_821CCBE0) { Draw(ctx, base, __imp__sub_821CCBE0, ViewCentre(base)); }
REX_HOOK_RAW(sub_821F5D10) { Draw(ctx, base, __imp__sub_821F5D10, ViewCentre(base)); }

// The crosshair stays over the point the world's camera aims at, the boxes around targets on
// the targets.
REX_HOOK_RAW(pd_gun_draw_sight) { Draw(ctx, base, __imp__pd_gun_draw_sight, Crosshair(base)); }
REX_HOOK_RAW(pd_sight_draw_target_box) { Draw(ctx, base, __imp__pd_sight_draw_target_box, kWholeFrame); }

// Text over the world (the boxes' labels, the horizon scanner) keeps its shape where it starts.
REX_HOOK_RAW(sub_82236F38)
{
  if (CurrentLayout().narrowed)
    __imp__sub_82236F38(ctx, base);
  else
    Draw(ctx, base, __imp__sub_82236F38, {true, float(int32_t(guest::Load32(base, ctx.r4.u32)))});
}

// The round lenses: the CamSpy's and the IR scanner's, over a picture as wide as the frame.
REX_HOOK_RAW(sub_82156050)
{
  ctx.f1.f64 = float(ctx.f1.f64 * NarrowScale());
  __imp__sub_82156050(ctx, base);
}
REX_HOOK_RAW(pd_view_draw_ir_binoculars) { Draw(ctx, base, __imp__pd_view_draw_ir_binoculars, Eyepieces(base)); }

REX_HOOK_RAW(sub_822BC248)
{
  const Layout outer = CurrentLayout();
  const uint32_t gdlptr = ctx.r4.u32;
  guest::Store32(base, gdlptr, UseLayout(base, guest::Load32(base, gdlptr), kFrameCentre));
  __imp__sub_822BC248(ctx, base);
  guest::Store32(base, gdlptr, UseLayout(base, guest::Load32(base, gdlptr), outer));
}

// Suns and lens flares: placed by the world's camera, round around their own centre.
REX_HOOK_RAW(sub_82245930)
{
  if (!CurrentLayout().narrowed && ctx.lr != kGlareSprite)
  {
    const uint32_t width = ctx.r5.u32;
    guest::StoreFloat(base, width, guest::LoadFloat(base, width) * NarrowScale());
  }
  __imp__sub_82245930(ctx, base);
}

// These small in-function changes are emitted by patches.toml on codegen.

// pd_view_draw_ir_lens: the circle's half width per line of its height.
void PdrIrLensWidth(PPCRegister &scale)
{
  scale.f64 = float(scale.f64 * NarrowScale());
}
