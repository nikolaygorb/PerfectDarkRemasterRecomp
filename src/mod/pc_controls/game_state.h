// XBLA input/menu layout, shared by the game-side PC controls.
#pragma once

#include <rex/input/device_assignment.h>

#include "../../game/g_vars.h"
#include "../../game/player.h"
#include "../../guest/memory.h"

namespace pc_controls
{
  constexpr uint32_t kOptions = 0x82641950;
  constexpr uint32_t kOptionSize = 216;
  constexpr uint32_t kOptionPad = 109;
  constexpr uint32_t kAutoAim = 2;
  constexpr uint32_t kStage = 0x826492E0;
  constexpr uint32_t kTitleStage = 90;
  constexpr uint32_t kPlayerControl = 0x82656740;

  inline uint32_t ProfileForPlayer(const uint8_t *base, uint32_t slot)
  {
    return slot < 4 ? guest::Load32(base, pd::g_vars::kAddress + 132 + slot * 128 + 112) : 12;
  }

  inline int PadForPlayer(const uint8_t *base, uint32_t slot)
  {
    const uint32_t profile = ProfileForPlayer(base, slot);
    return profile < 12 ? int8_t(base[kOptions + profile * kOptionSize + kOptionPad]) : -1;
  }

  inline uint32_t PlayerSlotForPad(const uint8_t *base, uint32_t pad)
  {
    if (pad >= 4) return 4;
    for (uint32_t slot = 0; slot < 4; ++slot)
    {
      if (guest::Load32(base, pd::g_vars::kAddress + pd::g_vars::kPlayers + slot * 4) &&
          PadForPlayer(base, slot) == int(pad)) return slot;
    }
    // The solo profile can use the game's automatic (-1) controller selection.
    if (pd::g_vars::PlayerCount(base) == 1 && PadForPlayer(base, 0) == -1 &&
        pad == rex::input::KeyboardUser()) return 0;
    return 4;
  }

  inline uint32_t MousePlayer(const uint8_t *base)
  {
    const uint32_t slot = PlayerSlotForPad(base, rex::input::KeyboardUser());
    return slot < 4 ? guest::Load32(base, pd::g_vars::kAddress + pd::g_vars::kPlayers + slot * 4) : 0;
  }

  inline bool SteersView(const uint8_t *base, uint32_t slot)
  {
    return slot < 4 && guest::Load32(base, kStage) != kTitleStage && base[kPlayerControl + slot] &&
           pd::g_vars::TickMode(base) == pd::g_vars::kTickModeNormal;
  }
}
