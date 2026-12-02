#include <rex/hook.h>
#include <rex/runtime.h>

#include "../../game_cvars.h"
#include "game_state.h"
#include "pc_controls.h"

REX_EXTERN(__imp__sub_82595C28);
REX_EXTERN(__imp__sub_82595D00);
REX_EXTERN(__imp__sub_8225E910);
REX_EXTERN(__imp__sub_8226C9F0);

REX_HOOK_RAW(sub_8225E910)
{
  pc_controls::Tick(ctx, base);
  __imp__sub_8225E910(ctx, base);
}

REX_HOOK_RAW(sub_82595C28)
{
  const uint32_t user = ctx.r3.u32, output = ctx.r4.u32;
  __imp__sub_82595C28(ctx, base);
  if (ctx.r3.u32 == 0) pc_controls::FilterState(base, user, output);
}

REX_HOOK_RAW(sub_82595D00)
{
  if (pc_controls::TakeKeystroke(ctx.r3.u32, ctx.r5.u32, base)) ctx.r3.u64 = 0;
  else __imp__sub_82595D00(ctx, base);
}

REX_HOOK_RAW(sub_8226C9F0)
{
  __imp__sub_8226C9F0(ctx, base);
  ctx.r3.u64 = pc_controls::TextFor(base, ctx.r3.u32);
}

// These small in-function changes are emitted by patches.toml on codegen.
// Head update  before it hands on the eye offset (r1+80), up (r1+96)
// and look (r1+112): with view bob off, the values of its own standing-still path, the eye at
// standheight (player+1052) with no sideways sway, level look and up.
void PdrHeadVectors(PPCRegister &stack)
{
  if (REXCVAR_GET(pdr_view_bob)) return;
  auto *base = rex::Runtime::instance()->virtual_membase();
  const uint32_t player = pd::g_vars::CurrentPlayer(base);
  if (!player) return;
  guest::StoreVec3(base, stack.u32 + 80, {0, guest::LoadFloat(base, player + 1052), 0});
  guest::StoreVec3(base, stack.u32 + 112, {0, 0, 1});
  guest::StoreVec3(base, stack.u32 + 96, {0, 1, 0});
}

void PdrAutoAimDefaults(PPCRegister &result, PPCRegister &flags)
{
  if (!REXCVAR_GET(pdr_default_auto_aim)) result.u64 = flags.u64 & ~uint64_t(pc_controls::kAutoAim);
}
void PdrAutoAimRestore(PPCRegister &enabled)
{
  enabled.u64 = REXCVAR_GET(pdr_default_auto_aim) ? 1 : 0;
}
void PdrAutoAimProfile(PPCRegister &flags, PPCRegister &profile)
{
  if (REXCVAR_GET(pdr_default_auto_aim)) return;
  const auto *base = rex::Runtime::instance()->virtual_membase();
  flags.u64 = (flags.u64 & ~uint64_t(pc_controls::kAutoAim)) |
              (guest::Load32(base, profile.u32) & pc_controls::kAutoAim);
}
