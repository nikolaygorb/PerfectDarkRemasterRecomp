// perfectdarkremasterrecomp - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#include <cstdlib>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/rex_app.h>
#include <rex/runtime.h>

#include "debug_tools.h"
#include "game_cvars.h"
#include "game_patches.h"
#include "mod/mouse_look/mouse_look.h"
#include "mod/third_person/third_person.h"
#include "mod/pc_controls/pc_controls.h"
#include "render/engine/engine.h"
#include "render/graphics_backend.h"
#include "render/single_pass.h"
#include "thread_sampler.h"
#include "timing/frame_rate.h"
#include "utils.h"

#ifdef REXGLUE_ENABLE_PERF_COUNTERS
#include <rex/perf/counter.h>
#endif

class PerfectdarkremasterrecompApp : public rex::ReXApp
{
public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext &ctx)
  {
    return std::unique_ptr<PerfectdarkremasterrecompApp>(new PerfectdarkremasterrecompApp(ctx, "perfectdarkremasterrecomp",
                                                                                          PPCImageConfig));
  }

  void OnPreSetup(rex::RuntimeConfig &config) override
  {
    pdr::LoadGpuPlugin(config);
    pdr::render::ConfigureSinglePass();
    pdr::engine::ConfigureRenderer();
  }

  // void OnLoadXexImage(std::string& xex_image) override {}
  void OnPostLoadXexImage() override
  {
    game_patches::ApplyTextureNoiseFix();
    pdr::engine::Initialize();
  }

  void OnCreateDialogs(rex::ui::ImGuiDrawer *drawer) override
  {
    // Registered before OnPostSetup reloads the settings files, so the key
    // can be rebound from mapping.toml.
    third_person::RegisterBinds();

    // Window exists from this point on. Native mouse look (pdr_mouse_look) only
    // takes the mouse over while the hook in src/mod/mouse_look/hook.cpp runs.
    // While an SDK overlay (F4 settings, console) is open the pointer stays free.
    mouse_look::MouseLook::Get().Attach(window(), drawer, [this]
                                        { return HasInteractiveOverlay(); });
    pc_controls::Attach(window());
  }

  void OnPostSetup() override
  {
    utils::LoadSettingsFiles();
    pdr::timing::InitializeFrameRate();
    pdr::StartThreadSampler();

#ifdef REXGLUE_ENABLE_PERF_COUNTERS
    // SDK exposes the perf_log_csv cvar but never wires it up; do it here so
    // --perf_log_csv=<path> actually produces per-frame CSV output.
    // Use GetFlagByName to avoid needing a cross-DLL declaration of the cvar.
    rex::perf::SetCsvLogPath(rex::cvar::GetFlagByName("perf_log_csv"));
#endif

    // Run debug tools only if enabled via hardware.toml (dev_debug_runtime = true)
    if (REXCVAR_GET(dev_debug_runtime))
    {
      debug_tools::PerformMissingFunctionScan();
      debug_tools::PerformStubSweep();
    }
  }

  void OnShutdown() override
  {
    pdr::engine::Shutdown();
    pc_controls::Detach();
#ifdef REXGLUE_ENABLE_PERF_COUNTERS
    rex::perf::FlushCsv();
#endif
  }

  // ReXApp ends the process without OnShutdown: the scene stream stops here.
  void OnPreTerminateTitle() override
  {
    pdr::engine::Shutdown();
  }

  void OnConfigurePaths(rex::PathConfig &paths) override
  {
    // --game_data_root / REX_GAME_DATA_ROOT still win: this cvar is read
    // before any config file loads, so it's already non-empty here if set.
    if (paths.game_data_root.empty())
    {
      paths.game_data_root = utils::RepoRoot() / "assets";
    }

    // Hardware/rendering settings become the SDK's primary config file, so
    // the in-game Settings overlay's "Save to config" also lands here.
    paths.config_path = utils::SettingsDir() / "hardware.toml";

    // Input mapping lives in its own file, loaded manually below (the SDK
    // only auto-loads the single path above).
    utils::LoadSettingsFiles();
  }

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  // void OnPreSetup(rex::RuntimeConfig& config) override {}
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostLoadXexImage() override {}
  // void OnPostSetup() override {}
  // void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {}
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementNotificationDialog() override;
  // void OnShutdown() override {}
  // void OnConfigurePaths(rex::PathConfig& paths) override {}
};
