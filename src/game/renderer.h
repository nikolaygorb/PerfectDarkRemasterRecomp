#pragma once

#include <cstdint>

#include "../guest/memory.h"

namespace pd::renderer
{
  constexpr uint32_t kAddress = 0x82655BE0;

  constexpr uint32_t kMainVs = 128;    // vs "main": clip-space positions, world and HUD
  constexpr uint32_t kNormVs = 528;    // vs "vs_main_norm": the same with normals
  constexpr uint32_t kFrameWidth = 596;  // u32 back buffer size
  constexpr uint32_t kFrameHeight = 600;
  constexpr uint32_t kViewport = 604;  // D3DVIEWPORT9 of the last display list viewport
  constexpr uint32_t kTileCount = 660; // u32 predicated tiles this frame (query slots)
  constexpr uint32_t kDevice = 11728;  // D3D device

  // The triangle batch: indices written this frame and those already drawn.
  constexpr uint32_t kBatch = 3056;
  constexpr uint32_t kBatchWritten = kBatch + 896;
  constexpr uint32_t kBatchDrawn = kBatch + 904;

  constexpr float kWorldMinClip = 127.0f / 128.0f; // VS c250.x of world draws

  inline uint32_t Device(const uint8_t *base)
  {
    return guest::Load32(base, kAddress + kDevice);
  }

  // Triangles waiting in the batch: the next batch draw still belongs to what came before.
  inline bool BatchPending(const uint8_t *base)
  {
    return guest::Load32(base, kAddress + kBatchWritten) != guest::Load32(base, kAddress + kBatchDrawn);
  }

  inline bool WorldVertexShader(const uint8_t *base, uint32_t shader)
  {
    return shader && (shader == guest::Load32(base, kAddress + kMainVs) ||
                      shader == guest::Load32(base, kAddress + kNormVs));
  }
} // namespace pd::renderer
