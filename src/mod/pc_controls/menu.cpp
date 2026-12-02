// Game-side navigation. Layout offsets describe the XBLA menu structures;
// pointer routing and action scheduling live here.
#include "pc_controls.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <vector>

#include <rex/hook.h>
#include <rex/runtime.h>

#include "../../game_cvars.h"
#include "game_state.h"

REX_EXTERN(pd_menu_is_item_disabled);

namespace pc_controls
{
  namespace
  {
    constexpr uint32_t kMenu = 0x82639650;
    constexpr uint32_t kMenuStride = 8636;
    constexpr int kItemSize = 20;
    using Clock = std::chrono::steady_clock;

    bool Readable(uint32_t address, uint32_t size)
    {
      auto *rt = rex::Runtime::instance();
      if (!rt || !rt->memory() || !address || uint64_t(address) + size > 0x100000000ull) return false;
      while (size)
      {
        auto *heap = rt->memory()->LookupHeap(address);
        rex::memory::HeapAllocationInfo info{};
        if (!heap || !heap->QueryRegionInfo(address, &info) ||
            !(info.state & rex::memory::kMemoryAllocationCommit) || !(info.protect & rex::memory::kMemoryProtectRead)) return false;
        const uint64_t end = uint64_t(info.base_address) + info.region_size;
        if (end <= address) return false;
        const uint32_t step = uint32_t(std::min<uint64_t>(size, end - address));
        address += step;
        size -= step;
      }
      return true;
    }

    struct Row
    {
      uint32_t item, type;
      int block;
      float x, y, width, height;
      bool enabled;
      bool Contains(float px, float py) const
      {
        return px >= x && px < x + width && py >= y && py < y + height;
      }
    };
    struct Layout
    {
      uint32_t menu = 0, dialog = 0;
      float x = 0, y = 0, width = 0, height = 0;
      bool editing = false, tabs = false;
      std::vector<Row> rows;
    };

    bool Focusable(uint32_t type)
    {
      switch (type)
      {
      case 0: case 1: case 6: case 11: case 14: case 18: case 21:
      case 23: case 26: case 27: case 28: case 29: return false;
      default: return type < 29;
      }
    }

    bool Enabled(PPCContext &ctx, uint8_t *base, uint32_t dialog, uint32_t item)
    {
      rex::CallFrame call(ctx);
      call.ctx.r3.u64 = item;
      call.ctx.r4.u64 = dialog;
      pd_menu_is_item_disabled(call.ctx, base);
      return call.ctx.r3.u32 == 0;
    }

    bool ReadLayout(PPCContext &ctx, uint8_t *base, Layout &layout)
    {
      const uint32_t user = rex::input::KeyboardUser();
      if (user >= 4) return false;
      const uint32_t slot = PlayerSlotForPad(base, user);
      layout.menu = kMenu + (slot < 4 ? slot : 0) * kMenuStride;
      struct MenuPlayerScope
      {
        uint8_t *base;
        uint32_t previous;
        ~MenuPlayerScope() { guest::Store32(base, 0x82641454, previous); }
      } scope{base, guest::Load32(base, 0x82641454)};
      guest::Store32(base, 0x82641454, slot < 4 ? slot : 0);
      const int depth = int16_t(guest::Load16(base, layout.menu + 0x4F4));
      if (depth < 1 || depth > 16) return false;
      layout.dialog = guest::Load32(base, layout.menu + 0x4F8);
      if (!Readable(layout.dialog, 0x70)) return false;
      const uint32_t definition = guest::Load32(base, layout.dialog);
      if (!Readable(definition, 24)) return false;
      const uint32_t items = guest::Load32(base, definition + 8);
      if (!Readable(items, kItemSize)) return false;
      layout.x = float(int32_t(guest::Load32(base, layout.dialog + 0x14)));
      layout.y = float(int32_t(guest::Load32(base, layout.dialog + 0x18)));
      layout.width = float(int32_t(guest::Load32(base, layout.dialog + 0x1C)));
      layout.height = float(int32_t(guest::Load32(base, layout.dialog + 0x20)));
      if (layout.width <= 8 || layout.width > 640 || layout.height <= 8 || layout.height > 240 ||
          layout.x < 0 || layout.x > 640 || layout.y < 0 || layout.y > 240) return false;
      layout.editing = guest::Load32(base, layout.dialog + 12) != 0;
      const uint32_t layer = layout.menu - 100 + uint32_t(depth) * 72;
      layout.tabs = base[layer + 68] >= 2 && base[layer + 68] <= 17;
      const int first = base[layout.dialog + 4], columns = base[layout.dialog + 5];
      const int column_end = int(guest::Load32(base, layout.menu + 0x744));
      const int row_end = int(guest::Load32(base, layout.menu + 0x68C));
      if (columns < 1 || column_end > 18 || first + columns > column_end || row_end < 1 || row_end > 100) return true;
      const float scroll = float(int32_t(guest::Load32(base, layout.dialog + 0x64)));
      float x = layout.x;
      for (int c = 0; c < columns; ++c)
      {
        const uint32_t column = layout.menu + 0x690 + uint32_t((first + c) * 10);
        const int width = int16_t(guest::Load16(base, column));
        const int first_row = guest::Load16(base, column + 6), rows = base[column + 8];
        if (width < 0 || width > 640 || first_row + rows > 100) return false;
        float y = layout.y + 12 + scroll;
        for (int r = 0; r < rows && first_row + r < row_end; ++r)
        {
          const uint32_t data = guest::Load32(base, layout.menu + 0x4FC + uint32_t((first_row + r) * 4));
          const int height = int16_t(data >> 16);
          const uint32_t item = items + ((data >> 8) & 255) * kItemSize;
          if (!Readable(item, kItemSize)) return false;
          const uint32_t type = base[item];
          if (height > 0 && y + height > layout.y + 12 && y < layout.y + layout.height)
          {
            layout.rows.push_back({item, type, int8_t(data), x, std::max(y, layout.y + 12),
                c + 1 == columns ? layout.x + layout.width - x : float(width),
                std::min(y + height, layout.y + layout.height) - std::max(y, layout.y + 12),
                Focusable(type) && Enabled(ctx, base, layout.dialog, item)});
          }
          y += height;
        }
        x += width;
      }
      return true;
    }

    void PointDropdown(uint8_t *base, const Layout &layout, const Row &row, float y)
    {
      if (row.block < 0 || row.block >= 80) return;
      const uint32_t block = layout.menu + 0x748 + uint32_t(row.block * 4);
      const int current = int16_t(guest::Load16(base, block));
      const int target = int16_t(guest::Load16(base, block + 4));
      const int height = int16_t(guest::Load16(base, block + 6));
      constexpr int line = 12;
      const int middle = height / 2 / line * line;
      // A scrolling list follows its selection. Only a stationary dropdown
      // permits direct pointing; other lists are driven through normal input.
      if (height <= 0 || height > 240 || current != target || target != middle) return;
      const float top = std::min(row.y + 1, layout.y + layout.height - height + 2);
      const int index = int(std::floor((y - top) / line));
      if (index >= 0 && index < height / line) guest::Store16(base, block + 2, uint16_t(index));
    }
  }

  void TickMenu(PPCContext &ctx, uint8_t *base)
  {
    static uint32_t last_dialog = 0;
    static bool dragging = false, slider_moved = false, slider_was_open = false;
    static float slider_travel = 0;
    static int steps = 0;
    static Clock::time_point next_step{};
    Layout layout;
    const bool open = ReadLayout(ctx, base, layout);
    SetMenuActive(open);
    if (!open)
    {
      last_dialog = 0;
      dragging = false;
      slider_travel = 0;
      steps = 0;
      return;
    }
    if (!MenuActive()) return;
    const Pointer pointer = ReadPointer();
    if (last_dialog != layout.dialog)
    {
      last_dialog = layout.dialog;
      dragging = false;
      slider_travel = 0;
      steps = 0;
      return; // an opening click never activates the new page
    }
    const uint32_t focus = guest::Load32(base, layout.dialog + 8);
    const Row *focused = nullptr, *hovered = nullptr;
    for (const auto &row : layout.rows)
    {
      if (row.item == focus) focused = &row;
      if (row.enabled && row.Contains(pointer.x, pointer.y)) hovered = &row;
    }
    const bool dropdown = layout.editing && focused && focused->type == 12;
    const bool slider = layout.editing && focused && focused->type == 8;
    if (!layout.editing && hovered && (pointer.moved || pointer.select))
      guest::Store32(base, layout.dialog + 8, hovered->item);
    if (dropdown && pointer.moved) PointDropdown(base, layout, *focused, pointer.y);
    if (pointer.back)
    {
      dragging = false;
      slider_travel = 0;
      QueueButton(slider ? 0x1000 : 0x2000);
    }
    if (pointer.select)
    {
      slider_was_open = slider;
      slider_moved = false;
      if (slider) dragging = true;
      else if (hovered)
      {
        const bool carousel = hovered->type == 17;
        if (carousel && (pointer.x < hovered->x + hovered->width * 0.25f ||
                         pointer.x > hovered->x + hovered->width * 0.75f))
          QueueStick(pointer.x < hovered->x + hovered->width * 0.5f ? -32000 : 32000, 0);
        else { QueueButton(0x1000); dragging = hovered->type == 8; }
      }
      else if (dropdown) QueueButton(0x1000);
      else if (layout.tabs && (pointer.x < layout.x || pointer.x > layout.x + layout.width))
        QueueStick(pointer.x < layout.x ? -32000 : 32000, 0);
    }
    if (dragging && slider)
    {
      if (pointer.held && pointer.dx != 0)
      {
        slider_travel += pointer.dx;
        slider_moved = true;
      }
      if (std::abs(slider_travel) >= 1.0f)
      {
        const float travel = std::clamp(slider_travel, -4.0f, 4.0f);
        QueueStick(int16_t(std::copysign(8000.0f + std::abs(travel) * 5800.0f, travel)), 0, 20);
        slider_travel -= travel;
      }
      else if (!pointer.held)
      {
        if (slider_moved || slider_was_open) QueueButton(0x1000);
        dragging = false;
      }
    }
    if (pointer.wheel)
    {
      if (slider) QueueStick(pointer.wheel > 0 ? 12000 : -12000, 0);
      else steps = std::clamp(steps - pointer.wheel, -8, 8);
    }
    if (steps && Clock::now() >= next_step)
    {
      const int direction = steps > 0 ? 1 : -1;
      QueueStick(0, int16_t(direction * -32000), 45);
      steps -= direction;
      next_step = Clock::now() + std::chrono::milliseconds(120);
    }
  }
}
