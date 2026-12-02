// pdr_unlock_all_multiplayer / pdr_unlock_all_cheats: everything the profile has
// not earned yet counts as unlocked.
//
// The game's menus and rules ask one function each:
//  - mpIsFeatureUnlocked(feature): Combat Simulator arenas, weapons, characters,
//    scenarios and options;
//  - cheatIsUnlocked(cheat): which cheats the Cheats menu offers (each still has
//    to be switched on there).
// Only the answer changes; the saved progress is never written. Turning the
// option off brings back what the profile really has. The idea and the two
// functions come from CaiusCodes' Perfect Dark XBLA PC Recomp (The Unlicense).
#include "../game/functions.h"
#include "../game_cvars.h"

REX_HOOK_RAW(pd_mplayer_is_feature_unlocked)
{
  if (!REXCVAR_GET(pdr_unlock_all_multiplayer))
  {
    __imp__pd_mplayer_is_feature_unlocked(ctx, base);
    return;
  }
  ctx.r3.u64 = 1;
}

REX_HOOK_RAW(pd_cheats_is_unlocked)
{
  if (!REXCVAR_GET(pdr_unlock_all_cheats))
  {
    __imp__pd_cheats_is_unlocked(ctx, base);
    return;
  }
  ctx.r3.u64 = 1;
}
