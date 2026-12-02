// g_vars.h - g_Vars, the game's global state (offsets from the game's debug field tables)
#pragma once

#include <cstdint>

#include "../guest/memory.h"

namespace pd::g_vars
{
  constexpr uint32_t kAddress = 0x82648BF8;

  // Frame timing from the game clock (46.875 MHz ticks).
  constexpr uint32_t kDiffFrame60F = 4;      // f32, frames (at 60 Hz) since the last frame
  constexpr uint32_t kDiffFrame60FReal = 16; // f32, same
  constexpr uint32_t kThisFrameTicks = 28;   // u32, clock ticks since the last frame
  constexpr uint32_t kLostFrameTime240 = 36; // s32, ticks not yet counted in diffframe240
  constexpr uint32_t kMinInc60 = 40;         // u32, frames (at 60 Hz) a frame lasts at least
  constexpr uint32_t kDiffFrame240 = 64;     // u32, frames (at 240 Hz) since the last frame
  constexpr uint32_t kDiffFrame240F = 72;    // f32, same
  constexpr uint32_t kThisFrame240 = 88;     // u32, sum of diffframe240
  constexpr uint32_t kDiffFrame240FReal = 92; // f32, same
  constexpr uint32_t kTotalFrames240 = 1844; // u32, sum of diffframe240 as well

  constexpr uint32_t kLvUpdate60fReal = 76; // f32, frames (at 60 Hz) this tick, 0 = paused
  constexpr uint32_t kPlayers = 100; // struct player *players[4]
  constexpr uint32_t kCurrentPlayer = 1188;
  constexpr uint32_t kCurrentPlayerStats = 1192;
  constexpr uint32_t kStatsScaleBgToGfx = 116; // f32 in playerstats (bg_get_scale_bg2gfx)
  constexpr uint32_t kTickMode = 1228;
  constexpr uint32_t kCutsceneMode = 1792; // u32, nonzero while a cutscene is playing
  constexpr uint32_t kMpIsRunning = 1332;
  constexpr uint32_t kUseNumPlayers = 1744; // nonzero: the player count is kNumPlayers
  constexpr uint32_t kNumPlayers = 1818;    // u8

  enum TickMode : uint32_t
  {
    kTickModeNormal = 1,
    kTickModeCutscene = 6,
  };

  inline uint32_t CurrentPlayer(const uint8_t *base)
  {
    return guest::Load32(base, kAddress + kCurrentPlayer);
  }

  inline float ScaleBgToGfx(const uint8_t *base)
  {
    const uint32_t stats = guest::Load32(base, kAddress + kCurrentPlayerStats);
    return stats ? guest::LoadFloat(base, stats + kStatsScaleBgToGfx) : 0.0f;
  }

  inline float LvUpdate60fReal(const uint8_t *base)
  {
    return guest::LoadFloat(base, kAddress + kLvUpdate60fReal);
  }

  inline uint32_t TickMode(const uint8_t *base)
  {
    return guest::Load32(base, kAddress + kTickMode);
  }

  inline bool InCutscene(const uint8_t *base)
  {
    return TickMode(base) == kTickModeCutscene && guest::Load32(base, kAddress + kCutsceneMode) != 0;
  }

  inline bool MpIsRunning(const uint8_t *base)
  {
    return guest::Load32(base, kAddress + kMpIsRunning) != 0;
  }

  // PLAYERCOUNT() (pd_playermgr_get_player_count).
  inline uint32_t PlayerCount(const uint8_t *base)
  {
    if (guest::Load32(base, kAddress + kUseNumPlayers) != 0)
    {
      return base[kAddress + kNumPlayers];
    }
    uint32_t count = 0;
    for (uint32_t i = 0; i < 4; ++i)
    {
      count += guest::Load32(base, kAddress + kPlayers + i * 4) != 0;
    }
    return count;
  }
} // namespace pd::g_vars
