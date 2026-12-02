#include <rex/logging.h>

#include "../game/functions.h"
#include "../game/platform.h"
#include "../guest/memory.h"

namespace platform = pd::platform;

REX_HOOK_RAW(pd_platform_show_signin_ui)
{
  using namespace platform;
  const uint32_t state = kPlatform + kPlatformSigninState;
  const uint32_t timer = kUsers + kUsersRescanTimer;
  const bool ui_was_up = base[kPlatform + kPlatformSystemUiUp] != 0;

  __imp__pd_platform_show_signin_ui(ctx, base);

  // The UI opened in this call: it was down before, and now the UI is up and the
  // state is 5.
  if (ui_was_up || base[kPlatform + kPlatformSystemUiUp] == 0 ||
      guest::Load32(base, state) != kSigninWaitUi)
    return;
  if (guest::LoadFloat(base, timer) < kRescanDelay) guest::StoreFloat(base, timer, kRescanDelay);
  REXLOG_INFO("Sign-in UI: profile rescan armed before the UI-closed notification");
}
