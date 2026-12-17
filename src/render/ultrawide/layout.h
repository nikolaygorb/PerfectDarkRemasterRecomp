#pragma once

#include <cstdint>

namespace pdr::ultrawide
{
  struct Layout
  {
    bool narrowed = false; // false: drawn across the whole frame, like the world
    float centre = 0.0f;   // the x that stays in place, in the game's 640 pixels
  };

  inline constexpr Layout kWholeFrame{};
  inline constexpr Layout kFrameCentre{true, 320.0f};

  Layout CurrentLayout();

  // Commands written from here on are drawn in `layout`. Returns the display list's new end.
  uint32_t UseLayout(uint8_t *base, uint32_t gdl, const Layout &layout);
} // namespace pdr::ultrawide
