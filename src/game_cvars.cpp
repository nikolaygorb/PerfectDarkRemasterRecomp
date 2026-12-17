#include "game_cvars.h"

#include "timing/frame_rate.h"

REXCVAR_DEFINE_STRING(graphics_backend, "any", "GPU",
                      "Graphics API backend: any, d3d12, vulkan, d3d11 (experimental)")
    .allowed({"any", "d3d12", "d3d11", "vulkan"});

// Experimental port of the community xenia-canary "Fix texture noise on
// NVIDIA GPUs" patch for Perfect Dark (584109C2). Off by default to match
// upstream.
REXCVAR_DEFINE_BOOL(pdr_texture_noise_fix, false, "Gameplay",
                    "Experimental: fix texture noise on NVIDIA GPUs (ported "
                    "from xenia-canary game-patches)");

REXCVAR_DEFINE_BOOL(pdr_log_gpu_wait, false, "Debug",
                    "Debug: log how long the render thread waits for command ring space")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_INT32(pdr_sample_threads_after_s, 0, "Debug",
                     "Debug: after this many seconds, sample the busiest threads once and log "
                     "their hottest functions, 0 = off")
    .range(0, 3600);
REXCVAR_DEFINE_INT32(pdr_sample_threads_duration_s, 10, "Debug",
                     "Debug: how long the thread sampler samples for")
    .range(1, 120);

REXCVAR_DEFINE_INT32(pdr_gpu_wait_mode, 1, "Performance",
                     "Pause between polls while the game waits for free command-buffer space: "
                     "0 = busy spin (original), 1 = yield the core, 2 = sleep 200us, "
                     "3 = 64 CPU pauses (stays on the core, sees the free space soonest)")
    .range(0, 3)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_INT32(pdr_target_fps, pdr::timing::kConsoleFps, "Gameplay",
                     "Frame-rate cap, with and without vsync. The game speed follows real time "
                     "at any rate")
    .range(pdr::timing::kMinFps, pdr::timing::kMaxFps)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_INT32(pdr_glare_query_wait_ms, 30, "GPU",
                     "Light glares read their occlusion queries three frames later. With "
                     "occlusion_query = async or strict, wait up to this long for a result "
                     "that is not ready yet instead of hiding the glare, 0 = don't wait")
    .range(0, 100)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

// Native scene stream (src/render/engine): FSR / XeSS / DLSS and frame generation.
REXCVAR_DEFINE_STRING(pdr_render_single_pass, "auto", "Render/Engine",
                      "Draw the frame in one pass at 720p instead of four 1080p strips (predicated "
                      "tiling), without the game's MSAA. Temporal upscalers and frame generation need "
                      "it. auto: when an upscaler, frame generation or native_scene_frames is set at "
                      "start; native_resolution_scale below 1.5 is raised to 1.5 (1080p) then")
    .allowed({"auto", "on", "off"})
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_BOOL(pdr_engine_scene_auto_opaque, false, "Render/Engine",
                    "The SDK snapshots the scene before its first blended draw: the reactive mask "
                    "(translucent pixels) for FSR and XeSS (experimental: red in native_scene_debug 4)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_BOOL(pdr_tp_enable, false, "Gameplay",
                    "Third-person camera (solo only): camera behind Joanna, body shown, "
                    "first-person gun hidden")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_DOUBLE(pdr_tp_offset_x, 35.0, "Gameplay",
                      "Third-person camera offset, camera-local X (right)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_DOUBLE(pdr_tp_offset_y, 15.0, "Gameplay",
                      "Third-person camera offset, camera-local Y (up)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_DOUBLE(pdr_tp_offset_z, -170.0, "Gameplay",
                      "Third-person camera offset, camera-local Z (forward, < 0 = behind)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_BOOL(pdr_mouse_look, true, "Mouse",
                    "Native mouse look: on foot the mouse turns the camera directly (1:1, no "
                    "dead zone or response curve) instead of emulating the right stick. "
                    "Elsewhere (menus, hoverbike, CamSpy) the stick emulation stays in charge. "
                    "Needs mnk_mode and mnk_mouse")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_DOUBLE(pdr_mouse_sensitivity, 2.0, "Mouse",
                      "Mouse look sensitivity: camera turn per mouse count = 0.022 deg x this "
                      "(as in Source games)")
    .range(0.01, 100.0)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_BOOL(pdr_mouse_invert_x, false, "Mouse", "Invert the horizontal mouse look axis")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_BOOL(pdr_mouse_invert_y, false, "Mouse", "Invert the vertical mouse look axis")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_BOOL(pdr_mouse_zoom_scaling, true, "Mouse",
                    "Scale mouse look with the camera's field of view, so zoomed aiming turns "
                    "the picture by the same amount per mouse count")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_DOUBLE(pdr_mouse_zoom_sensitivity, 1.0, "Mouse",
                      "Extra mouse look factor while zoomed in; the turn is already scaled to "
                      "the FOV")
    .range(0.01, 10.0)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REXCVAR_DEFINE_BOOL(pdr_skip_live_prompt, false, "Gameplay",
                    "Answer the startup \"Gamer Profile not online\" prompt with "
                    "\"Continue playing offline\" (headless would pick \"Connect\" and hang)");

REXCVAR_DEFINE_BOOL(pdr_skip_intro, false, "Gameplay",
                    "Start at the menu: the legal screen only until the game has loaded, no Rare "
                    "and Perfect Dark logos");

REXCVAR_DEFINE_BOOL(pdr_unlock_all_multiplayer, false, "Gameplay",
                    "Every Combat Simulator arena, weapon, character and option is unlocked "
                    "(saves are not changed)");
REXCVAR_DEFINE_BOOL(pdr_unlock_all_cheats, false, "Gameplay",
                    "Every cheat is available in the Cheats menu; each still has to be switched "
                    "on (saves are not changed)");

REXCVAR_DEFINE_BOOL(pdr_menu_mouse, true, "PC Controls", "Mouse navigation in game menus");
REXCVAR_DEFINE_BOOL(pdr_keyboard_prompts, true, "PC Controls",
                    "Show keyboard bindings in the mouse player's instructions");
REXCVAR_DEFINE_BOOL(pdr_view_bob, true, "Accessibility", "Camera movement from walking and breathing");
REXCVAR_DEFINE_BOOL(pdr_default_auto_aim, false, "Accessibility",
                    "Auto-aim in new profiles and restored control defaults");
REXCVAR_DEFINE_BOOL(pdr_cutscene_skip, true, "Accessibility",
                    "Skip a cutscene with a new left click or controller A press");
REXCVAR_DEFINE_BOOL(pdr_mouse_devices, true, "PC Controls",
                    "Mouse steering for the CamSpy, hoverbike and guided Slayer rocket");
REXCVAR_DEFINE_DOUBLE(pdr_mouse_device_sensitivity, 1.0, "PC Controls",
                      "Mouse steering sensitivity for remote devices and vehicles")
    .range(0.1, 5.0);
REXCVAR_DEFINE_INT32(pdr_deadzone_left, 30, "PC Controls", "In-game left stick dead zone, percent")
    .range(0, 30);
REXCVAR_DEFINE_INT32(pdr_deadzone_right, 30, "PC Controls", "In-game right stick dead zone, percent")
    .range(0, 30);

// Rare's 2010 title update options (src/mod/advanced_control/).
REXCVAR_DEFINE_BOOL(pdr_n64_explosions, true, "Gameplay",
                    "Explosions last as long as on the N64, as in Rare's 2010 update; false: as in "
                    "this version (about a quarter as long)");
REXCVAR_DEFINE_BOOL(pdr_secondary_fire_reset, true, "Advanced Control",
                    "Weapons go back to their primary function where the game resets them (the "
                    "original); false keeps each weapon's chosen function");
REXCVAR_DEFINE_BOOL(pdr_lock_sight, false, "Advanced Control",
                    "When not aiming, the crosshair stays in the centre (or on an auto-aim target) "
                    "instead of swinging as you turn");
REXCVAR_DEFINE_INT32(pdr_aim_sensitivity, -1, "Advanced Control",
                     "Stick look speed while aiming, 0-255 (128 = the update's default); -1 = this "
                     "version's fixed speed")
    .range(-1, 255);
REXCVAR_DEFINE_BOOL(pdr_southpaw, false, "Advanced Control",
                    "Controller: the two sticks swapped (move and strafe on the right)");
REXCVAR_DEFINE_BOOL(pdr_legacy_controls, false, "Advanced Control",
                    "Controller: left stick moves and turns, right stick strafes and looks up/down, "
                    "left stick aims (with Southpaw: only the up/down axes swapped)");
REXCVAR_DEFINE_BOOL(pdr_swap_triggers, false, "Advanced Control",
                    "Controller: the left and right triggers swapped in play");

// Enable runtime debug tools (stub sweep, missing function scan)
REXCVAR_DEFINE_BOOL(dev_debug_runtime, false, "Debug",
                    "Enable runtime debug tools (stub sweep, missing function scan)");
