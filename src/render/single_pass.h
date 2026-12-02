// single_pass.h - The frame in one pass instead of predicated tiles.
#pragma once

namespace pdr::render
{
  // pdr_render_single_pass, decided once (auto: a temporal upscaler, frame generation or
  // native_scene_frames is set at start). The scene stream (src/render/engine) needs it.
  bool SinglePass();

  // Before the GPU starts (the plugin's flags exist): the single pass is 720p, so a
  // native_resolution_scale below 1.5 becomes 1.5, the 1080p output of the strips.
  void ConfigureSinglePass();
} // namespace pdr::render
