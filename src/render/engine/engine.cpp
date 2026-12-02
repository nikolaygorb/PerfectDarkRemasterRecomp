#include "engine.h"

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/runtime.h>

#include "scene_probe.h"

namespace pdr::engine
{
  void ConfigureRenderer()
  {
    constexpr const char *kObjectMotion = "native_scene_object_motion";
    if (rex::cvar::GetFlagSource(kObjectMotion) == rex::cvar::Source::kDefault &&
        rex::cvar::SetFlagByName(kObjectMotion, "false"))
      REXLOG_INFO("PD scene: {} = false (4J's batches have no per-object draws)", kObjectMotion);
  }

  // The XEX is the one the code was generated from (the SDK's xex_image_check), so the hooked
  // functions and Perfect Dark's addresses hold.
  void Initialize()
  {
    auto *runtime = rex::Runtime::instance();
    if (!runtime || !runtime->memory())
      return;
    scene::Initialize(*runtime);
  }

  void Shutdown() { scene::Shutdown(); }
} // namespace pdr::engine
