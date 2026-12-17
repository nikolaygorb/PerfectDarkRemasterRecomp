#include "layout.h"

#include <array>
#include <cmath>

#include <rex/hook.h>
#include <rex/runtime.h>

#include "../../game/renderer.h"
#include "../../guest/memory.h"
#include "../engine/device_layout.h"
#include "aspect.h"

REX_EXTERN(__imp__sub_823377E0); // D3D SetViewportF(device; f1 x, f2 y, f3 width, f4 height, z range)
REX_EXTERN(__imp__sub_823371C8); // D3D SetScissorRect(device, rect)
REX_EXTERN(__imp__sub_82269EA0); // 4J: rectangle (renderer, x, y, width, height in quarter pixels, ...)
REX_IMPORT(sub_82337A48, SetViewport, void(uint32_t, uint32_t)); // D3D SetViewport(device, viewport)

namespace
{
  using namespace pdr::ultrawide;
  using pdr::engine::kScissorRect;

  constexpr uint32_t kPipeSync = 0xE7000000; // the renderer draws its batch, then does nothing
  constexpr uint32_t kLayoutCommand = 0xC04C4100; // G_NOOP with a tag; bit 0: narrowed
  constexpr uint32_t kFillCommand = 0x8226719C;   // sub_822653B8's untextured rectangles
  constexpr int32_t kGameWidth = 640;

  Layout written; // the display list being written
  Layout running; // the one being run, centre in back buffer pixels
  std::array<int32_t, 4> scissor{}; // left, top, right, bottom as the game asked for

  int32_t FrameWidth(const uint8_t *base)
  {
    return int32_t(guest::Load32(base, pd::renderer::kAddress + pd::renderer::kFrameWidth));
  }

  float Narrowed(float x, float centre) { return centre + (x - centre) * NarrowScale(); }

  // The running layout's scissor. One that reaches the frame's sides still does, for the fills
  // that do; the rest is cut by the viewport.
  void StoreScissor(uint8_t *base, uint32_t device)
  {
    auto [left, top, right, bottom] = scissor;
    if (running.narrowed && left > 0)
      left = int32_t(std::floor(Narrowed(float(left), running.centre)));
    if (running.narrowed && right < FrameWidth(base))
      right = int32_t(std::ceil(Narrowed(float(right), running.centre)));
    guest::Store32(base, device + kScissorRect, uint32_t(left));
    guest::Store32(base, device + kScissorRect + 8, uint32_t(right));
  }
} // namespace

namespace pdr::ultrawide
{
  Layout CurrentLayout() { return written; }

  uint32_t UseLayout(uint8_t *base, uint32_t gdl, const Layout &layout)
  {
    written = layout;
    if (NarrowScale() == 1.0f)
      return gdl;
    guest::Store32(base, gdl, kPipeSync);
    guest::Store32(base, gdl + 4, 0);
    guest::Store32(base, gdl + 8, kLayoutCommand | uint32_t(layout.narrowed));
    guest::StoreFloat(base, gdl + 12, layout.centre);
    return gdl + 16;
  }
} // namespace pdr::ultrawide

REX_HOOK_RAW(sub_823377E0)
{
  if (running.narrowed)
  {
    ctx.f1.f64 = Narrowed(float(ctx.f1.f64), running.centre);
    ctx.f3.f64 = std::round(float(ctx.f3.f64) * NarrowScale()); // the device drops the fraction
  }
  __imp__sub_823377E0(ctx, base);
}

REX_HOOK_RAW(sub_823371C8)
{
  const uint32_t device = ctx.r3.u32, stored = device + kScissorRect;
  // SetViewport and the scissor switch pass the stored rectangle again, already in place.
  const bool requested = ctx.r4.u32 != stored;
  __imp__sub_823371C8(ctx, base);
  if (!requested)
    return;
  for (uint32_t i = 0; i < 4; ++i)
    scissor[i] = int32_t(guest::Load32(base, stored + i * 4));
  if (!running.narrowed)
    return;
  StoreScissor(base, device);
  ctx.r3.u64 = device;
  ctx.r4.u64 = stored;
  __imp__sub_823371C8(ctx, base);
}

// Fills made to reach the 16:9 frame's sides (backgrounds, banners, black borders) reach the
// wider one's.
REX_HOOK_RAW(sub_82269EA0)
{
  constexpr int32_t kFrameRight = kGameWidth * 4;
  const int32_t left = ctx.r4.s32, right = left + ctx.r6.s32;
  if (!running.narrowed || ctx.lr != kFillCommand || (left > 0 && right < kFrameRight))
  {
    __imp__sub_82269EA0(ctx, base);
    return;
  }
  const float centre = running.centre * float(kFrameRight) / float(FrameWidth(base));
  const auto place = [centre](int32_t x) { return int32_t(std::lround(Narrowed(float(x), centre))); };
  const int32_t placed_left = left > 0 ? place(left) : left;
  const int32_t placed_right = right < kFrameRight ? place(right) : right;
  ctx.r4.s64 = placed_left;
  ctx.r6.s64 = placed_right - placed_left;
  running.narrowed = false;
  __imp__sub_82269EA0(ctx, base);
  running.narrowed = true;
  SetViewport(pd::renderer::Device(base), pd::renderer::kAddress + pd::renderer::kViewport);
}

// These small in-function changes are emitted by patches.toml on codegen.

// sub_822653B8, every no-op it skips (command = its address).
void PdrLayoutCommand(PPCRegister &command)
{
  if (NarrowScale() == 1.0f)
    return;
  auto *base = rex::Runtime::instance()->virtual_membase();
  const uint32_t word = guest::Load32(base, command.u32);
  if ((word & ~1u) != kLayoutCommand)
    return;
  using namespace pd::renderer;
  running.narrowed = word & 1;
  running.centre = guest::LoadFloat(base, command.u32 + 4) *
                   float(FrameWidth(base)) / float(kGameWidth);
  const uint32_t device = Device(base);
  StoreScissor(base, device);
  SetViewport(device, kAddress + kViewport); // applies the scissor too
}
