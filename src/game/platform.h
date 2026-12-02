// platform.h - 4J's platform layer: profiles, sign-in and system message boxes
#pragma once

#include <cstdint>

namespace pd::platform
{
  // A message box request (pd_platform_show_message_box's first argument).
  // The answer is 0 while the box is up, then which button closed it.
  constexpr uint32_t kMessageBoxAnswer = 160;

  enum Answer : uint32_t
  {
    kAnswerSecondButton = 3,
  };

  // Localized string ids of the startup "Gamer Profile not online" box:
  // "Connect to Xbox LIVE" / "Continue playing offline".
  constexpr uint32_t kStringProfileNotOnlineTitle = 0x8C74;
  constexpr uint32_t kStringProfileNotOnlineText = 0x8C75;

  // The platform object pd_platform_tick_signin runs on.
  constexpr uint32_t kPlatform = 0x82652D08;
  constexpr uint32_t kPlatformSigninState = 108; // word
  constexpr uint32_t kPlatformSystemUiUp = 129;  // byte, cleared by XN_SYS_UI (off)

  enum SigninState : uint32_t
  {
    kSigninWaitUi = 5, // XShowSigninUI is up: wait for it, then check who signed in
  };

  // Signed-in users manager. XN_SYS_SIGNINCHANGED arms the rescan timer with
  // 1.25 s; at 0 the profiles are read again.
  constexpr uint32_t kUsers = 0x826539E0;
  constexpr uint32_t kUsersRescanTimer = 1760; // float, seconds
  constexpr float kRescanDelay = 1.25f;
} // namespace pd::platform
