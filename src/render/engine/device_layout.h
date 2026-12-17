#pragma once

#include <array>
#include <cmath>
#include <cstdint>

#include "../../guest/memory.h"

namespace pdr::engine
{
  // Command ring: the D3D code checks cursor <= safe end, then writes with stwu (the
  // cursor is the last written word); reserving more is its own business.
  inline constexpr uint32_t kRingCursor = 48, kRingSafeEnd = 56;
  inline constexpr uint32_t kConstantBegin = 1920; // VS float constants c0..c255 (big-endian)
  inline constexpr uint32_t kMinClipRegister = 250; // MinClip of 4J's vertex shaders
  inline constexpr uint32_t kViewport = 12824;      // floats x, y, width, height, min z, max z
  inline constexpr uint32_t kScissorRect = 12852;   // s32 left, top, right, bottom
  inline constexpr uint32_t kVertexShader = 12872;

  struct DeviceSnapshot
  {
    uint32_t vertex_shader = 0;
    float min_clip = 0;
    bool viewport_valid = false;         // whole guest pixels
    std::array<uint32_t, 4> viewport{}; // x, y, width, height
    uint64_t Area() const { return uint64_t(viewport[2]) * viewport[3]; }
  };

  inline DeviceSnapshot SnapshotDevice(const uint8_t *base, uint32_t device)
  {
    DeviceSnapshot out;
    out.vertex_shader = guest::Load32(base, device + kVertexShader);
    out.min_clip = guest::LoadFloat(base, device + kConstantBegin + kMinClipRegister * 16);
    out.viewport_valid = true;
    for (uint32_t i = 0; i < 4; ++i)
    {
      const float value = guest::LoadFloat(base, device + kViewport + i * 4);
      if (!std::isfinite(value) || value < 0 || value > 16384 || value != std::floor(value))
      {
        out.viewport_valid = false;
        continue;
      }
      out.viewport[i] = uint32_t(value);
    }
    out.viewport_valid = out.viewport_valid && out.viewport[2] && out.viewport[3];
    return out;
  }
} // namespace pdr::engine
