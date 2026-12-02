// Advanced Control and the N64 explosions: options of Rare's 2010 title update, which this
// version (1.3) lacks, re-created. Ported from Perfect Dark XBLA PC Recomp by CaiusCodes
// (The Unlicense): https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp
//
//  - pdr_n64_explosions: explosions last as long as on the N64 (this version's are about a
//    quarter of that), with a smoke pool twice as big;
//  - pdr_secondary_fire_reset: off keeps each weapon's chosen function where the game would
//    set it back to the primary one;
//  - pdr_lock_sight: when not aiming, the crosshair stays centred (or on an auto-aim target)
//    instead of swinging as the view turns;
//  - pdr_aim_sensitivity: the look speed while aiming with a stick (the update's slider);
//  - pdr_southpaw, pdr_legacy_controls, pdr_swap_triggers: controller layouts.
//
// The game-side changes are mid-asm hooks (patches.toml); the controller layouts act on the
// pad state in pc_controls::FilterState.
#pragma once

#include <cstdint>

namespace advanced_control
{
  // Once per frame: applies a changed pdr_n64_explosions to the explosion table.
  void Tick(uint8_t *base);

  // How the controller of guest user `user` is laid out right now. Nothing is swapped while
  // the user's player has a menu or the weapon quick menu open, or while the keyboard and
  // mouse are in the hands of the keyboard user (pad_in_hands false): only a gamepad gets
  // the layouts.
  struct PadLayout
  {
    bool swap_x = false;        // the sticks' left / right axes trade places
    bool swap_y = false;        // the sticks' up / down axes trade places
    bool swap_triggers = false; // left and right triggers trade places
  };
  PadLayout LayoutFor(const uint8_t *base, uint32_t user, bool pad_in_hands);
} // namespace advanced_control
