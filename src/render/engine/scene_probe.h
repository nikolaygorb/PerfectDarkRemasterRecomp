#pragma once

#include <cstdint>

namespace rex
{
  class Runtime;
}

namespace pdr::engine::scene
{
  // Starts tracking when the GPU plugin takes scene markers. The stream runs while the SDK's
  // consumer is on (a temporal upscaler, frame generation, native_scene_frames), switched at
  // the next frame.
  void Initialize(rex::Runtime &runtime);
  bool Enabled(); // tracking: frames and the display list's points

  // Building the display list (lv_render, before the previous frame's Swap): a player's view
  // (player_render_hud, its HUD's display list address), then where the view's scene and its
  // post-processing (glares, lenses, fades) end. The scene ends before the first-person gun,
  // which clears the depth buffer first (OnBuildGun), else before the glares' second
  // occlusion queries (OnBuildSceneEnd).
  void OnBuildView(uint32_t gdl);
  void OnBuildGun(uint32_t gdl);
  void OnBuildSceneEnd(uint32_t gdl);
  void OnBuildPostEnd(uint32_t gdl);

  // Running it (sub_822653B8), every command: true for one the stream waits for.
  bool Watches(uint32_t command);
  void OnCommand(uint32_t command);
  void AfterBatch(uint32_t device);     // a batch of triangles is drawn
  void BeforeFrameEnd(uint32_t device); // the frame's draws are done (EndTiling, copy, Swap follow)
  void BeforeSwap(uint32_t device);
  void OnSwap(uint32_t device);
  void Shutdown();
} // namespace pdr::engine::scene
