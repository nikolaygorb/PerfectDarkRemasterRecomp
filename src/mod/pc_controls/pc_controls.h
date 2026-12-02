// PC controls: mouse in menus, keyboard prompts, mouse steering of the CamSpy, hoverbike and
// guided rocket, stick dead zones, cutscene skip, view bob and auto-aim options.
// Ported from Perfect Dark XBLA PC Recomp by CaiusCodes (The Unlicense):
// https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp
#pragma once

#include <cstdint>

namespace rex::ui { class Window; }
struct PPCContext;

namespace pc_controls
{
  // Attach before guest execution; Detach while the UI and runtime still exist.
  void Attach(rex::ui::Window *window);
  void Detach();
  void Tick(PPCContext &ctx, uint8_t *base);
  void FilterState(uint8_t *base, uint32_t user, uint32_t state);
  uint32_t TextFor(uint8_t *base, uint32_t text);
  bool KeyboardPrompts(uint32_t user);
  // Guest user `user` plays with a gamepad now: not the keyboard user, or the keyboard user
  // whose last input came from the pad.
  bool PadInHands(uint32_t user);

  struct Pointer
  {
    float x = 320.0f, y = 110.0f;
    bool moved = false, select = false, back = false, held = false;
    float dx = 0.0f;
    int wheel = 0;
  };
  Pointer ReadPointer();
  void SetMenuActive(bool active);
  bool MenuActive();
  void QueueButton(uint16_t buttons, int milliseconds = 80);
  void QueueStick(int16_t x, int16_t y, int milliseconds = 70);
  bool TakeKeystroke(uint32_t user, uint32_t output, uint8_t *base);

  // All guest calls and guest-memory writes stay on the guest thread.
  void TickMenu(PPCContext &ctx, uint8_t *base);
}
