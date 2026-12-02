// advanced_control.cpp - see advanced_control.h.
#include "advanced_control.h"

#include <algorithm>
#include <atomic>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>

#include "../../game/g_vars.h"
#include "../../game_cvars.h"
#include "../../guest/memory.h"
#include "../pc_controls/game_state.h"
#include "../pc_controls/pc_controls.h"

namespace advanced_control
{
  namespace
  {
    // Explosion types: 26 entries of 44 bytes, the duration an s16 at +0x1C, in frames. This
    // version carries about a quarter of the N64's; the title update put the N64's back and
    // changed nothing else in the table.
    constexpr uint32_t kExplosionTypes = 0x825CBC70;
    constexpr uint32_t kExplosionTypeSize = 44;
    constexpr uint32_t kExplosionDuration = 0x1C;
    constexpr int kExplosionTypeCount = 26;
    constexpr int16_t kDurations13[kExplosionTypeCount] = {1,  7,  10, 11, 15, 15, 15, 15, 15,
                                                          15, 20, 22, 22, 22, 37, 1,  1,  125,
                                                          15, 45, 15, 11, 10, 22, 22, 45};
    constexpr int16_t kDurationsN64[kExplosionTypeCount] = {1,  30, 40, 45, 60, 60, 60, 60, 60,
                                                           60, 80, 90, 90, 90, 150, 1, 1,  500,
                                                           60, 180, 60, 45, 40, 90, 90, 180};

    // The per-player menu state (pc_controls menu.cpp's kMenu): +0x4F8 the open dialog.
    constexpr uint32_t kMenu = 0x82639650;
    constexpr uint32_t kMenuStride = 8636;
    constexpr uint32_t kMenuDialog = 0x4F8;
    constexpr uint32_t kActiveMenuMode = 600; // player u8: the weapon quick menu is open

    constexpr uint32_t kWeaponFarsight = 22;

    // Each controller's processed sticks (filled by sub_8225D9F8): s16 +36 right X, +38 right
    // Y, +40 left X, +42 left Y.
    constexpr uint32_t kPadSlots = 0x826540E0;
    constexpr uint32_t kPadSlotSize = 68;
    constexpr uint32_t kPlayerAiming = 296; // insightaimmode

    uint32_t PlayerOf(const uint8_t *base, uint32_t user)
    {
      const uint32_t slot = pc_controls::PlayerSlotForPad(base, user);
      return slot < 4 ? slot : 0;
    }

    bool MenuOpen(const uint8_t *base, uint32_t user)
    {
      const uint32_t slot = PlayerOf(base, user);
      if (guest::Load32(base, kMenu + slot * kMenuStride + kMenuDialog) != 0) return true;
      // The quick menu reads the controller slot's sticks itself: with them swapped it saw
      // one stick's X and the other's Y.
      const uint32_t player = guest::Load32(base, pd::g_vars::kAddress + pd::g_vars::kPlayers + slot * 4);
      return player && base[player + kActiveMenuMode] != 0;
    }
  } // namespace

  void Tick(uint8_t *base)
  {
    static std::atomic<int> applied{-1}; // -1 not yet, 0 this version's, 1 the N64's
    const int want = REXCVAR_GET(pdr_n64_explosions) ? 1 : 0;
    if (applied.load() == want) return;
    // An entry is written only while it holds one of the two known values.
    int written = 0, unknown = 0;
    for (int i = 0; i < kExplosionTypeCount; ++i)
    {
      const uint32_t at = kExplosionTypes + uint32_t(i) * kExplosionTypeSize + kExplosionDuration;
      const int16_t now = int16_t(guest::Load16(base, at));
      const int16_t to = want ? kDurationsN64[i] : kDurations13[i];
      if (now == to) continue;
      if (now != kDurations13[i] && now != kDurationsN64[i])
      {
        ++unknown;
        continue;
      }
      guest::Store16(base, at, uint16_t(to));
      ++written;
    }
    applied = want;
    REXLOG_INFO("Explosion durations: {} ({} entries written, {} unknown left alone)",
                want ? "N64" : "this version's", written, unknown);
  }

  PadLayout LayoutFor(const uint8_t *base, uint32_t user, bool pad_in_hands)
  {
    PadLayout layout;
    const bool southpaw = REXCVAR_GET(pdr_southpaw);
    const bool legacy = REXCVAR_GET(pdr_legacy_controls);
    const bool triggers = REXCVAR_GET(pdr_swap_triggers);
    if (!(southpaw || legacy || triggers) || !pad_in_hands || user >= 4 || MenuOpen(base, user))
      return layout;
    // The update's rules: Southpaw swaps the sticks, Legacy only their left / right axes (the
    // left stick turns, the right strafes), both together only the up / down axes.
    layout.swap_x = southpaw != legacy;
    layout.swap_y = southpaw;
    layout.swap_triggers = triggers;
    return layout;
  }
} // namespace advanced_control

// ---- Mid-asm hooks (patches.toml) ----------------------------------------------------------

// smokereset_reset before `stw r11,-7480(r10)`: r11 = the smoke count (30 / 60). The update
// doubled it with the N64 explosions, which leave more smoke alive at once. Read at each
// stage load.
void PdrSmokePool(PPCRegister &count)
{
  if (REXCVAR_GET(pdr_n64_explosions)) count.u64 = count.u32 * 2;
}

// The four places the game sets weapons back to their primary function (clearing the
// player's per-weapon function bits at player config +199): skipped with the reset off.
bool PdrKeepGunFunctions()
{
  return !REXCVAR_GET(pdr_secondary_fire_reset);
}

// move_process_input at `bne cr6,0x820f4c1c` (not aiming, no auto-aim target, after the
// CMP150 test): true takes the target / lock-on crosshair path for every weapon, as the
// update did with Lock Sight on; with no target the crosshair stays centred.
bool PdrLockSight()
{
  return REXCVAR_GET(pdr_lock_sight);
}

// Before `fmuls f12,f13,f0` in sub_820F1EA8 and move_process_input: f0 is the fixed 0.25
// (0.5 for the Farsight) aiming look speed factor, r3 the weapon. The update's slider (0-255,
// 128 its default) made it sens / 255 * 0.12 + 0.2 (Farsight * 0.2 + 0.4), in single
// precision with its own float constants.
void PdrAimSensitivity(PPCRegister &weapon, PPCRegister &factor)
{
  const int sens = REXCVAR_GET(pdr_aim_sensitivity);
  if (sens < 0) return;
  const bool farsight = weapon.u32 == advanced_control::kWeaponFarsight;
  const float scale = 0.003921568859368563f; // 1/255 as a float
  const float a = farsight ? 0.20000001788139343f : 0.11999998986721039f;
  const float b = farsight ? 0.4000000059604645f : 0.20000000298023224f;
  const float step = float(std::min(sens, 255)) * scale;
  factor.f64 = double(float(double(step) * double(a) + double(b))); // fmadds: one rounding
}

// move_process_input before `addi r3,r1,296`: the look input (X at r1+296, Y at r1+300) was
// just read from the right stick of controller r23's processed slot. Legacy, as the update:
//   Legacy:            right X, right Y - left Y while aiming (the left stick aims)
//   Legacy + Southpaw: left X, right Y - right X and left Y while aiming
void PdrLegacyLook(PPCRegister &stack, PPCRegister &controller)
{
  using namespace advanced_control;
  if (!REXCVAR_GET(pdr_legacy_controls) || controller.u32 >= 4) return;
  if (!pc_controls::PadInHands(controller.u32)) return;
  auto *base = rex::Runtime::instance()->virtual_membase();
  if (MenuOpen(base, controller.u32)) return;
  const uint32_t slot = kPadSlots + controller.u32 * kPadSlotSize;
  const uint32_t player = pd::g_vars::CurrentPlayer(base);
  const bool aiming = player && guest::Load32(base, player + kPlayerAiming) != 0;
  const auto axis = [&](uint32_t offset) { return uint32_t(int32_t(int16_t(guest::Load16(base, slot + offset)))); };
  if (aiming)
  {
    guest::Store32(base, stack.u32 + 296, axis(36));
    guest::Store32(base, stack.u32 + 300, axis(42));
  }
  else if (REXCVAR_GET(pdr_southpaw))
  {
    guest::Store32(base, stack.u32 + 296, axis(40));
    guest::Store32(base, stack.u32 + 300, axis(38));
  }
}
