#include "pc_controls.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>
#include <mutex>
#include <utility>

#include <rex/cvar.h>
#include <rex/ui/display_aspect.h>
#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>

#include "../../game_cvars.h"
#include "../advanced_control/advanced_control.h"
#include "../mouse_look/mouse_look.h"
#include "game_state.h"
#include "response.h"

namespace pc_controls
{
  namespace
  {
    using Clock = std::chrono::steady_clock;
    struct Keystroke { uint16_t key, flags; Clock::time_point due; };
    struct Pulse
    {
      uint16_t buttons = 0;
      int16_t x = 0, y = 0;
      Clock::time_point buttons_until{}, stick_until{};
      bool buttons_seen = false, stick_seen = false;
      std::deque<Keystroke> keys;
    };

    class Controls final : public rex::ui::WindowInputListener, public rex::ui::WindowListener
    {
    public:
      rex::ui::Window *window = nullptr;
      std::mutex mutex;
      Pointer pointer;
      std::array<Pulse, 4> pulses;
      std::array<std::array<uint8_t, 12>, 4> last_pad{};
      std::array<uint32_t, 4> packet_numbers{};
      std::array<bool, 4> cutscene_released{};
      std::array<bool, 4> keyboard_hints{true, true, true, true};
      std::array<Clock::time_point, 4> keyboard_at{};
      std::array<bool, 5> passed_mouse{};
      std::atomic<bool> menu{false}, focused{true}, cutscene{false};
      std::atomic<bool> attached{false};
      double height_pending = 0.0;
      uint32_t last_device = 0;
      Clock::time_point height_at{};
      std::array<bool, 256> keys_down{};

      void OnLostFocus(rex::ui::UISetupEvent &) override
      {
        focused = false;
        std::lock_guard lock(mutex);
        pointer = {};
        pulses = {};
        keys_down.fill(false);
        passed_mouse.fill(false);
      }
      void OnGotFocus(rex::ui::UISetupEvent &) override { focused = true; }
      void OnClosing(rex::ui::UIEvent &) override
      {
        attached = false;
        if (window)
        {
          window->RemoveInputListener(this);
          window->RemoveListener(this);
          window = nullptr;
        }
        menu = false;
      }
      void OnDestroying(rex::ui::UIEvent &event) override { OnClosing(event); }

      void OnKeyDown(rex::ui::KeyEvent &event) override
      {
        const unsigned key = unsigned(event.virtual_key());
        std::lock_guard lock(mutex);
        if (key < keys_down.size()) keys_down[key] = true;
        const uint32_t user = rex::input::KeyboardUser();
        if (user < 4) { keyboard_hints[user] = true; keyboard_at[user] = Clock::now(); }
      }
      void OnKeyUp(rex::ui::KeyEvent &event) override
      {
        std::lock_guard lock(mutex);
        const unsigned key = unsigned(event.virtual_key());
        if (key < keys_down.size()) keys_down[key] = false;
      }
      // An SDK overlay (F4 settings, console) has the mouse: the game's menu pointer, clicks and
      // wheel leave it alone.
      static bool Overlay() { return mouse_look::MouseLook::Get().OverlayActive(); }

      void OnMouseMove(rex::ui::MouseEvent &event) override
      {
        if (!focused || Overlay()) return;
        std::lock_guard lock(mutex);
        const uint32_t user = rex::input::KeyboardUser();
        if (user < 4 && (event.dx() || event.dy()))
        { keyboard_hints[user] = true; keyboard_at[user] = Clock::now(); }
        if (!menu || !window) return;
        const float width = std::max(1.0f, float(window->GetActualPhysicalWidth()));
        const float height = std::max(1.0f, float(window->GetActualPhysicalHeight()));
        // Menus are 16:9 in the middle of a frame that may be wider.
        const auto drawn = rex::ui::display_aspect::GetTitleFrameAspect();
        const float frame_aspect = drawn.valid() ? float(drawn.value()) : 16.0f / 9.0f;
        const float picture_h = std::min(height, width / frame_aspect);
        const float picture_w = picture_h * 16.0f / 9.0f;
        const float x = (event.x() - (width - picture_w) * 0.5f) * 640.0f / picture_w;
        const float y = (event.y() - (height - picture_h) * 0.5f) * 220.0f / picture_h;
        pointer.dx += x - pointer.x;
        pointer.x = std::clamp(x, 0.0f, 640.0f);
        pointer.y = std::clamp(y, 0.0f, 220.0f);
        pointer.moved = true;
      }
      void OnMouseDown(rex::ui::MouseEvent &event) override
      {
        const bool overlay = Overlay();
        std::lock_guard lock(mutex);
        const int button = int(event.button()) - 1;
        if (button < 0 || button >= 5) return;
        if (overlay)
        {
          passed_mouse[button] = true; // its release is passed on too
          return;
        }
        const uint32_t user = rex::input::KeyboardUser();
        if (user < 4) { keyboard_hints[user] = true; keyboard_at[user] = Clock::now(); }
        if ((menu || (cutscene && REXCVAR_GET(pdr_cutscene_skip))) && button < 2)
        {
          if (button == 0) { pointer.select = true; pointer.held = true; }
          else pointer.back = true;
          event.set_handled(true);
        }
        else passed_mouse[button] = true;
      }
      void OnMouseUp(rex::ui::MouseEvent &event) override
      {
        std::lock_guard lock(mutex);
        const int button = int(event.button()) - 1;
        if (button < 0 || button >= 5) return;
        if (button == 0) pointer.held = false;
        if (!passed_mouse[button]) event.set_handled(true);
        passed_mouse[button] = false;
      }
      void OnMouseWheel(rex::ui::MouseEvent &event) override
      {
        if (Overlay()) return;
        std::lock_guard lock(mutex);
        if (menu)
        {
          pointer.wheel = std::clamp(pointer.wheel + event.scroll_y() / 120, -8, 8);
          event.set_handled(true);
        }
      }
    } controls;

    void ButtonLocked(uint32_t user, uint16_t buttons, int milliseconds)
    {
      if (user >= 4) return;
      auto &pulse = controls.pulses[user];
      const auto now = Clock::now();
      const auto until = now + std::chrono::milliseconds(milliseconds);
      pulse.buttons |= buttons;
      pulse.buttons_until = std::max(pulse.buttons_until, until);
      pulse.buttons_seen = false;
      for (const auto [bit, key] : {std::pair{0x1000, 0x5800}, {0x2000, 0x5801}, {0x0010, 0x5814}})
      {
        if (!(buttons & bit)) continue;
        if (pulse.keys.size() > 28) pulse.keys.clear();
        pulse.keys.push_back({uint16_t(key), 1, now});
        pulse.keys.push_back({uint16_t(key), 2, until});
      }
    }
  }

  void Attach(rex::ui::Window *window)
  {
    if (!window || controls.window) return;
    controls.window = window;
    controls.attached = true;
    // Above mnk (0), so its fire / aim binds don't see menu clicks; below ImGui (64), which
    // sees the mouse first.
    window->AddInputListener(&controls, 32);
    window->AddListener(&controls);
  }

  void Detach()
  {
    controls.attached = false;
    rex::ui::UIEvent event;
    controls.OnClosing(event);
  }
  bool MenuActive() { return controls.menu.load(); }
  void SetMenuActive(bool open)
  {
    const bool active = open && REXCVAR_GET(pdr_menu_mouse);
    if (controls.menu.exchange(active) != active)
    {
      std::lock_guard lock(controls.mutex);
      controls.pointer.select = controls.pointer.back = controls.pointer.moved = false;
      controls.pointer.dx = 0;
      controls.pointer.wheel = 0;
    }
    mouse_look::MouseLook::Get().SetSuspended(active);
  }
  Pointer ReadPointer()
  {
    std::lock_guard lock(controls.mutex);
    const Pointer result = controls.pointer;
    controls.pointer.select = controls.pointer.back = controls.pointer.moved = false;
    controls.pointer.dx = 0;
    controls.pointer.wheel = 0;
    return result;
  }
  void QueueButton(uint16_t buttons, int milliseconds)
  {
    std::lock_guard lock(controls.mutex);
    ButtonLocked(rex::input::KeyboardUser(), buttons, milliseconds);
  }
  void QueueStick(int16_t x, int16_t y, int milliseconds)
  {
    const uint32_t user = rex::input::KeyboardUser();
    if (user >= 4) return;
    std::lock_guard lock(controls.mutex);
    auto &pulse = controls.pulses[user];
    pulse.x = x;
    pulse.y = y;
    pulse.stick_seen = false;
    pulse.stick_until = Clock::now() + std::chrono::milliseconds(milliseconds);
  }
  bool TakeKeystroke(uint32_t user, uint32_t output, uint8_t *base)
  {
    if (!output || !controls.attached || !controls.focused) return false;
    std::lock_guard lock(controls.mutex);
    for (uint32_t i = 0; i < 4; ++i)
    {
      if (user != 255 && user != i) continue;
      auto &keys = controls.pulses[i].keys;
      if (keys.empty() || keys.front().due > Clock::now()) continue;
      const auto key = keys.front();
      keys.pop_front();
      guest::Store16(base, output, key.key);
      guest::Store16(base, output + 2, 0);
      guest::Store16(base, output + 4, key.flags);
      base[output + 6] = uint8_t(i);
      base[output + 7] = 0;
      return true;
    }
    return false;
  }
  bool KeyboardPrompts(uint32_t user)
  {
    std::lock_guard lock(controls.mutex);
    return user < 4 && user == rex::input::KeyboardUser() && controls.keyboard_hints[user];
  }
  bool PadInHands(uint32_t user)
  {
    std::lock_guard lock(controls.mutex);
    return user != rex::input::KeyboardUser() || user >= 4 || !controls.keyboard_hints[user];
  }
  void Tick(PPCContext &ctx, uint8_t *base)
  {
    advanced_control::Tick(base);
    if (!controls.attached) return;
    const bool scene = guest::Load32(base, kStage) != kTitleStage && pd::g_vars::InCutscene(base);
    if (controls.cutscene.exchange(scene) != scene) controls.cutscene_released.fill(false);
    TickMenu(ctx, base);
    // A reduced in-game dead zone needs the earlier filter to retain samples.
    // This changes configuration through the existing API, never SDK code.
    for (const auto &[setting, filter] : {std::pair{"pdr_deadzone_left", "left_stick_deadzone_percentage"},
         {"pdr_deadzone_right", "right_stick_deadzone_percentage"}})
      if (rex::cvar::Query<int32_t>(setting) < 30 && rex::cvar::Query<double>(filter) > 0.0)
        rex::cvar::SetFlagByName(filter, "0");
    if (scene && REXCVAR_GET(pdr_cutscene_skip) && !MenuActive())
    {
      const auto pointer = ReadPointer();
      if (pointer.select) QueueButton(0x0010);
    }
  }
  void FilterState(uint8_t *base, uint32_t user, uint32_t state)
  {
    if (user >= 4 || !state || !controls.attached || !controls.focused) return;
    struct PacketUpdate
    {
      uint8_t *base;
      uint32_t state, user;
      ~PacketUpdate()
      {
        std::lock_guard lock(controls.mutex);
        auto &previous = controls.last_pad[user];
        if (std::memcmp(previous.data(), base + state + 4, previous.size()) != 0)
        {
          std::memcpy(previous.data(), base + state + 4, previous.size());
          ++controls.packet_numbers[user];
        }
        guest::Store32(base, state, controls.packet_numbers[user]);
      }
    } packet{base, state, user};
    const auto now = Clock::now();
    uint16_t buttons = guest::Load16(base, state + 4);
    bool pad_in_hands = true;
    {
      std::lock_guard lock(controls.mutex);
      // Pad activity, not another player's connected device, changes prompts.
      if ((buttons || std::abs(int(int16_t(guest::Load16(base, state + 12)))) > 16000) &&
          now - controls.keyboard_at[user] > std::chrono::milliseconds(500) &&
          std::none_of(controls.keys_down.begin(), controls.keys_down.end(), [](bool down) { return down; }) &&
          std::none_of(controls.passed_mouse.begin(), controls.passed_mouse.end(), [](bool down) { return down; }))
        controls.keyboard_hints[user] = false;
      pad_in_hands = user != rex::input::KeyboardUser() || !controls.keyboard_hints[user];
      auto &pulse = controls.pulses[user];
      if (pulse.buttons_seen && now >= pulse.buttons_until) pulse.buttons = 0;
      buttons |= pulse.buttons;
      pulse.buttons_seen = true;
      if (!pulse.stick_seen || now < pulse.stick_until)
      {
        if (pulse.x || pulse.y)
        {
          guest::Store16(base, state + 8, uint16_t(pulse.x));
          guest::Store16(base, state + 10, uint16_t(pulse.y));
        }
        pulse.stick_seen = true;
      }
      else pulse.x = pulse.y = 0;
      if (controls.cutscene && REXCVAR_GET(pdr_cutscene_skip))
      {
        const bool held = (buttons & 0x1000) != 0;
        if (!held) controls.cutscene_released[user] = true;
        else if (controls.cutscene_released[user])
        {
          buttons |= 0x0010;
          controls.cutscene_released[user] = false;
        }
      }
    }
    guest::Store16(base, state + 4, buttons);
    // Advanced Control layouts (gamepad only). Each physical stick keeps its own dead zone; the
    // X axis that ends up turning the view starts where turning starts (14554), then the axes
    // trade places.
    const auto layout = advanced_control::LayoutFor(base, user, pad_in_hands);
    const int turn_start = 14554, zone_start = 10001;
    for (const auto [offset, percent, start] :
         {std::array{8, int(REXCVAR_GET(pdr_deadzone_left)), layout.swap_x ? turn_start : zone_start},
          {10, int(REXCVAR_GET(pdr_deadzone_left)), zone_start},
          {12, int(REXCVAR_GET(pdr_deadzone_right)), layout.swap_x ? zone_start : turn_start},
          {14, int(REXCVAR_GET(pdr_deadzone_right)), zone_start}})
    {
      guest::Store16(base, state + offset, uint16_t(RemapDeadzone(int16_t(guest::Load16(base, state + offset)), percent, start)));
    }
    const auto swap16 = [&](uint32_t a, uint32_t b)
    {
      const uint16_t value = guest::Load16(base, state + a);
      guest::Store16(base, state + a, guest::Load16(base, state + b));
      guest::Store16(base, state + b, value);
    };
    if (layout.swap_x) swap16(8, 12);
    if (layout.swap_y) swap16(10, 14);
    if (layout.swap_triggers) std::swap(base[state + 6], base[state + 7]);
    if (user != rex::input::KeyboardUser() || MenuActive() || !REXCVAR_GET(pdr_mouse_devices)) return;
    const uint32_t slot = PlayerSlotForPad(base, user);
    if (!SteersView(base, slot)) return;
    const uint32_t player = MousePlayer(base);
    if (!player) return;
    const uint32_t spy = guest::Load32(base, player + 1160);
    const bool camspy = spy >= 0x40000000 && spy < 0x50000000 && base[spy + 55];
    const bool bike = guest::Load32(base, player + pd::player::kMoveMode) == pd::player::kMoveModeBike;
    const bool rocket = guest::Load16(base, player + pd::player::kVisionMode) == 2;
    const uint32_t device = camspy ? spy : bike ? player + 2 : rocket ? player + 3 : 0;
    if (device != controls.last_device)
    {
      controls.last_device = device;
      controls.height_pending = 0.0;
    }
    if (!device) return;
    const auto motion = mouse_look::MouseLook::Get().ConsumeMotion();
    if (!motion) return;
    const double sensitivity = REXCVAR_GET(pdr_mouse_device_sensitivity);
    const double x = motion->x * (REXCVAR_GET(pdr_mouse_invert_x) ? -1 : 1);
    const double y = motion->y * (REXCVAR_GET(pdr_mouse_invert_y) ? 1 : -1);
    int16_t rx = SteeringAxis(x, sensitivity, camspy ? 12900 : 10300);
    int16_t ry = SteeringAxis(y, sensitivity, 10300);
    if (camspy)
    {
      if (now - controls.height_at > std::chrono::milliseconds(200)) controls.height_pending = 0.0;
      if (y != 0.0) controls.height_at = now;
      controls.height_pending = std::clamp(controls.height_pending + y * sensitivity, -72.0, 72.0);
      ry = 0;
      if (std::abs(controls.height_pending) >= 24.0)
      {
        const int direction = controls.height_pending > 0 ? 1 : -1;
        ry = int16_t(direction * 10600);
        controls.height_pending -= direction * 24.0;
      }
    }
    for (const auto [offset, value] : {std::pair{12, rx}, {14, ry}})
    {
      if (std::abs(int(value)) > std::abs(int(int16_t(guest::Load16(base, state + offset)))))
        guest::Store16(base, state + offset, uint16_t(value));
    }
  }
}
