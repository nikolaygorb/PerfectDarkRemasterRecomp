# Settings

Two hand-authored, checked-in config files that the `PerfectDarkRemasterRecomp` binary loads
automatically at startup, plus a downloaded controller mapping database and
this README.

| File | Covers |
|---|---|
| [`hardware.toml`](hardware.toml) | GPU plugin/backend, window, vsync, resolution, debug output, gameplay patches, accessibility, the third-person mod and split-screen (local players) |
| [`mapping.toml`](mapping.toml) | Input backend selection (gamepad/keyboard+mouse), key bindings, mod hotkeys, PC controls |
| [`gamecontrollerdb.txt`](gamecontrollerdb.txt) | SDL gamepad mappings for controllers it doesn't already recognize - not hand-authored, see below |
| [`split-screen.md`](split-screen.md) | Split-screen (local players): devices, examples, troubleshooting |
| [`faq.md`](faq.md) | Graphics options of the SDK: every rendering cvar, backends (incl. Direct3D 11), shader cache, debugging, and this game's upscalers. Adapted from the SDK's `docs/graphics-options.md` |
| [`texture-replacement.md`](texture-replacement.md) | HD texture packs. Copy of the SDK's docs |

Both files list only the settings this game uses, not every SDK cvar.

**Format: flat `key = value` only, no `[Table]` headers.** The loader reads
root-level keys only; a key under a `[Section]` header is silently ignored.

Configure the options exposed by the [launcher](../launcher/launcher.toml) before starting the game.
Edit `mapping.toml` for keyboard bindings, mod hotkeys and PC input settings;
edit `hardware.toml` for camera and accessibility defaults. Restart the game
after editing these files. Each player's auto-aim choice is changed in the
game's Control options and stored in their profile.

The launcher writes these files in place, keeping comments and unrelated
lines. The SDK's built-in settings overlay also saves runtime settings through
its "Save to config" button; its primary config file is `hardware.toml`.

## `hardware.toml` reference

| Key | Type | Default | Effect |
|---|---|---|---|
| `gpu_plugin` | string | `""` (`"native"` in the checked-in file) | GPU plugin to load: `"xenos"` (Xenos emulation, D3D12 / Vulkan / D3D11) or `"native"` (the SDK's native renderer, Vulkan only, early - see [`gpu-plugins.md`](../thirdparty/rexglue-sdk/docs/gpu-plugins.md)). Both are staged next to the exe. Set here rather than on the command line now - see root [README](../README.md#run). A `--gpu_plugin` flag would still override this file. |
| `graphics_backend` | string | `"any"` (`"vulkan"` in the checked-in file) | Graphics API backend: `"any"` (D3D12 first when both are compiled in), `"d3d12"`, `"vulkan"`, or `"d3d11"` (experimental, Windows only, never picked by `"any"` - see [`faq.md`](faq.md#direct3d-11-experimental)). The native renderer runs on Vulkan whatever is set here. Project-defined cvar (not from the SDK), wired up in [`src/render/graphics_backend.cpp`](../src/render/graphics_backend.cpp) (called from `OnPreSetup`) - it loads the plugin itself, with the requested backend or `"any"`, so the SDK's own auto-load is skipped. Falls back to automatic selection with a warning if the requested backend isn't compiled into `rexgpu-xenos`. |
| `vsync` | bool | `true` | Vertical sync. |
| `resolution_scale` | int | `1` | Internal render-target supersampling, independent of window/guest resolution. |
| `async_shader_compilation` | bool | `true` | Compile shaders on a background thread instead of blocking the render thread - reduces hitches when new shaders are first seen. |
| `native_2x_msaa` | bool | `true` (`false` in the checked-in file) | Native 2x MSAA on the emulated render targets. |
| `anisotropic_override` | int | `3` (`1` in the checked-in file) | Forces anisotropic texture filtering: `-1` no override (the game's own setting), `0` off, `1` = 1x, `2` = 2x, `3` = 4x, `4` = 8x, `5` = 16x. |
| `window_width` / `window_height` | int | `0` / `0` (`1920` / `1080` in the checked-in file) | Host window size; `0` = automatic. |
| `fullscreen` | bool | `true` | Host window fullscreen. |
| `monitor` | int | `0` | Host monitor index for fullscreen. |
| `resolution` | string | `""` (`"1920x1080"` in the checked-in file) | Guest ("TV") video mode reported to the game - affects the game's own UI scale/aspect logic, separate from the host window size above. |
| `present_letterbox` | bool | `true` | Letterbox instead of stretch when window and guest aspect ratios differ. |
| `display_aspect` | string | `"original"` (`"auto"` in the checked-in file) | SDK cvar, in the launcher as **Aspect ratio**: the shape the world is drawn for, 16:9 to 32:9. `"auto"` follows `resolution` in borderless fullscreen, else the window or display mode, so choosing an ultrawide `resolution` shows more at the sides; `"original"` keeps 16:9; or a ratio such as `"21:9"`. HUD, menus, sprites and round lenses keep their shape, 16:9 in the centre; fades, damage flashes and backgrounds cover the whole width. Changes while the game runs. Hooks in [`src/render/ultrawide/`](../src/render/ultrawide/layout.h). |
| `d3d12_debug` | bool | `false` | D3D12 debug layer. Leave off - noticeably slower. |
| `license_mask` | int | `0` | SDK cvar, read by `XamContentGetLicenseMask_entry` in `rexglue-sdk/src/kernel/xam/xam_content.cpp`. Each bit represents a granted license; bit 0 is "purchased". Default `0` makes XBLA titles run as trial and show "UNLOCK FULL VERSION". Set to `4294967295` (`0xFFFFFFFF`) to claim every license bit. |
| `headless` | bool | `false` | SDK cvar, read by `XamShowMessageBoxUI_entry` in `rexglue-sdk/src/kernel/xam/xam_ui.cpp`. When `true`, message-box dialogs auto-pick the active button instead of showing an ImGui dialog. Not for the startup "Gamer Profile not online" box: its active button is "Connect to Xbox LIVE", and the game then hangs waiting for LIVE - use `pdr_skip_live_prompt` for that one. |
| `pdr_texture_noise_fix` | bool | `false` | Experimental. Ported from the community xenia-canary `game-patches` "Fix texture noise on NVIDIA GPUs" patch for Perfect Dark (title `584109C2`). The address (`0x82014B7B`) is a plain data constant with no corresponding C++ statement, so it's applied as a direct guest-memory write by `ApplyTextureNoiseFix()` in [`src/game_patches.h`](../src/game_patches.h), called from `OnPostLoadXexImage()`. Skipped on Linux. Off by default, matching upstream (`true` in the checked-in file). |
| `pdr_gpu_wait_mode` | int | `1` | How the render thread waits for free GPU command-ring space: `0` busy spin (original), `1` yield the core, `2` sleep 200 µs, `3` 64 CPU pauses (stays on the core, sees the free space soonest). |
| `occlusion_query` | string | `"fast"` (`"async"` in the checked-in file) | SDK cvar. Light glares test their visibility with occlusion queries and read the results three frames later. `"fast"` hands them a "visible" guess, so glares show through walls. `"async"` writes only real results, but late, when the host GPU has them. `"strict"` waits for the results instead; the glares' three-frame delay leaves it little to wait for. |
| `depth_float24_convert_in_pixel_shader` / `depth_bias_shader_offset` | bool | `false` / `false` (both `true` in the checked-in file) | SDK cvars. Convert float24 depth in the pixel shader, and apply depth bias in the shader with a constant unit. The light glares' occlusion tests against the scene's depth need them (without them glares strobe or vanish on Vulkan). Set for every backend; which draws the shader bias covers is set by `depth_bias_shader_offset_scope` (see [`faq.md`](faq.md#accuracy-settings-per-game)). |
| `vulkan_hoist_shared_memory_uploads` | bool | `false` (`true` in the checked-in file) | SDK cvar, Vulkan only. Uploads vertex/index data the game rewrote mid-frame before the current batch of draws instead of breaking the batch for each upload. Turn off if geometry flickers. |
| `d3d11_adapter`, `d3d11_block_compressed_textures`, `d3d11_resolve_into_textures`, `d3d11_debug` | | `-1`, `true`, `false`, `false` | SDK cvars for the experimental Direct3D 11 backend (`graphics_backend = "d3d11"`); ignored on the other backends. See [`faq.md`](faq.md#direct3d-11-experimental). |
| `vulkan_device` | int | `-1` | SDK cvar: Vulkan device index, `-1` = automatic. |
| `pdr_target_fps` | int | `60` | Frame-rate cap, `30` to `240`; the launcher's **Framerate limit** offers 30, 60, 100, 120, 144 and 240. With vsync the game sets `guest_vblank_rate` from it, without vsync the main loop waits for the rest of the frame. The game speed follows real time at any frame rate. Changes while the game runs. Replaces `pdr_max_logic_hz`. Code in [`src/timing/`](../src/timing/frame_rate.h). |
| `pdr_glare_query_wait_ms` | int | `30` | With `occlusion_query = "async"` or `"strict"`, how long a glare waits for an occlusion result that is not ready yet instead of being hidden (`0` = don't wait). Hook in [`src/render/glare_query_wait.cpp`](../src/render/glare_query_wait.cpp). |
| `pdr_tp_enable` | bool | `false` | Third-person camera mod (solo only); also toggled in game with `bind_third_person`. See [`src/mod/third_person/README.md`](../src/mod/third_person/README.md). |
| `pdr_tp_offset_x` / `_y` / `_z` | double | `35` / `15` / `-170` | Third-person camera offset from the eye, camera-local, in game units (~cm): right, up, forward (negative = behind). |
| `pdr_skip_live_prompt` | bool | `false` (`true` in the checked-in file) | Answers the startup "Gamer Profile not online" box with "Continue playing offline" instead of showing it. |
| `pdr_skip_intro` | bool | `false` | Starts at the menu: the legal screen stays only until loading is done, and the Rare and Perfect Dark logos are skipped (the Xbox LIVE Arcade logo covers the loading and stays). Each step is logged (`pdr_skip_intro: title mode ...`). Code in [`src/platform/skip_intro.cpp`](../src/platform/skip_intro.cpp). |
| `pdr_unlock_all_multiplayer` | bool | `false` | Every Combat Simulator arena, weapon, character and option is unlocked. Only the check is answered, so saves are not changed; `false` brings back what the profile has. Code in [`src/platform/unlocks.cpp`](../src/platform/unlocks.cpp). |
| `pdr_unlock_all_cheats` | bool | `false` | Every cheat is available in the Cheats menu (each still has to be switched on). Saves are not changed. |
| `pdr_n64_explosions` | bool | `true` | Explosions last as long as on the N64, as Rare's 2010 update made them (this version's are about a quarter as long), with a smoke pool twice as big (from the next level). Code in [`src/mod/advanced_control/`](../src/mod/advanced_control/advanced_control.h). |
| `pdr_view_bob` | bool | `true` | Accessibility: camera sway from walking and breathing. `false` keeps the head still (mid-asm hook `PdrHeadVectors`, [`patches.toml`](../patches.toml)). |
| `pdr_cutscene_skip` | bool | `true` | Accessibility: a new left click or controller A press skips an in-engine cutscene. |
| `pdr_default_auto_aim` | bool | `false` | Accessibility: auto-aim of new profiles and of "restore defaults" in the control options. An existing profile keeps its own choice. |
| `user_language` | int | `1` | Game language: `1` English, `2` Japanese, `3` German, `4` French, `5` Spanish, `6` Italian; anything else is English. SDK cvar, returned for `XCONFIG_USER_LANGUAGE` by `ExGetXConfigSetting` (`rexglue-sdk/src/kernel/xboxkrnl/xboxkrnl_xconfig.cpp`). The game's statically linked `XGetLanguage` (`sub_825973E0`) reads that setting rather than the `XGetLanguage` import, so no hook is needed. Restart after changing it. |
| `max_local_users` | int | `1` (`2` in the checked-in file) | Split-screen: how many local players can be signed in, `1` to `4`. Player 1 is always signed in; players 2 and up sign in while a controller is assigned to them (connecting a gamepad signs the player in, disconnecting signs them out). The checked-in file sets `2`. SDK cvar, see [Split-screen](#split-screen) and [`split-screen.md`](split-screen.md). |
| `keyboard_own_player` | bool | `false` (commented out in the checked-in file) | Split-screen: keyboard and mouse are player 1 on their own and gamepads start at player 2, so two people can play with one gamepad. Only in automatic device assignment. SDK cvar. |
| `user_gamertag_2` | string | `""` | Split-screen: name the game shows for player 2 (max 15 bytes). Empty = `User(2)`. Not in the checked-in file; add it to use it. |
| `input_player1` / `input_player2` | string | `"auto"` | Split-screen: explicit device lists for players 1 and 2 (`keyboard`, `pad1`-`pad4`, `pads`, `none`, `auto`). Not in the checked-in file; add them to use them. See [`split-screen.md`](split-screen.md#choosing-devices-input_player1-input_player2). |
| `dev_debug_runtime` | bool | `false` | Debug: stub sweep and missing-function scan, writing `logs/stub_sweep.txt` and `logs/missed_functions.txt` (large). |
| `unregistered_function_log` | string | `""` (`"unregistered_functions.txt"` in the checked-in file) | SDK cvar, debug: appends each guest address called without a recompiled function to this file, as a `[functions]` entry for the manifest. |
| `trace_gpu_prefix` | string | `""` (`"traces"` in the checked-in file) | SDK cvar, debug: folder for GPU frame traces recorded with `bind_gpu_trace`; empty = recording off. |
| `frame_stats_interval` | int | `0` (commented out in the checked-in file) | SDK cvar, debug: logs frame pacing and the renderer's times every this many seconds. |
| `pdr_log_gpu_wait` | bool | `false` | Debug: logs how long the render thread waits for command-ring space. |
| `pdr_sample_threads_after_s` / `_duration_s` | int | `0` / `10` | Debug: after this many seconds (`0` = off), sample the busiest threads for the given time once and log their hottest functions. |

## Split-screen

The runtime can sign in up to four local players, as a console does when a second person picks up a controller. `hardware.toml` ships with `max_local_users = 2`, so two local players work out of the box:

- **Player 1:** keyboard and mouse plus gamepad 1.
- **Player 2:** gamepad 2, signed in as soon as it is connected (and signed out when it is unplugged).
- **Per-player profile:** each player keeps their own in-game options (look inversion, sensitivity, button layout) under `profile/User/`, `profile/User2/`, and so on; save games are shared (kept under player 1).
- **Two people, one gamepad:** uncomment `keyboard_own_player = true` - keyboard and mouse become player 1, the gamepad becomes player 2.
- **Three or four players:** set `max_local_users = 3` or `4`; players 3 and 4 get gamepads 3 and 4 (automatic mode only).
- **Custom assignment:** `input_player1` / `input_player2` choose the devices of players 1 and 2 explicitly.

The runtime only tells the game who is signed in and which controller belongs to whom; the game decides how split-screen looks and when it accepts new players. Many games only look for new players on the menu or join screen, so connect the second gamepad there or before starting. Per-player gamepad button remapping is not available. Full details, ten ready-made examples and troubleshooting: [`split-screen.md`](split-screen.md).

## `mapping.toml` reference

| Key | Type | Default | Effect |
|---|---|---|---|
| `input_backend` | string | `"sdl"` | `""` is rejected by validation (logs a warning, falls back to default) - must be an explicit `"sdl"` or `"xinput"`. |
| `hid_mappings_file` | string | `"gamecontrollerdb.txt"` | Extra SDL gamepad mappings loaded for controllers SDL doesn't already recognize, or `""` to skip. `gamecontrollerdb.txt` next to the exe is staged by `CMakeLists.txt` from [`gamecontrollerdb.txt`](gamecontrollerdb.txt) in this folder, sourced from [mdqinc/SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) - re-copy that file from upstream any time to refresh it. |
| `guide_button` | bool | `false` (`true` in the checked-in file) | Whether the controller Guide/PS button is routed to the guest. |
| `mnk_mode` | bool | `false` (`true` in the checked-in file) | Enables keyboard-as-controller input, merged in alongside any physical gamepad (see below). |
| `mnk_mouse` | bool | `false` (`true` in the checked-in file) | Routes mouse movement to the right stick when `mnk_mode` is on. Off means the right stick only comes from the `keybind_rstick_*` keys. |
| `mnk_sensitivity` | double | `1.0` | Mouse sensitivity for the right stick, range `0.01`-`10.0`. With `pdr_mouse_look` on it only applies where native mouse look doesn't run (and, with `pdr_mouse_devices` off, the hoverbike and CamSpy). |
| `pdr_mouse_look` | bool | `true` | Native mouse look: on foot the mouse turns the camera directly, skipping the game's stick dead zone and response curve. Drives the player whose controller is the keyboard. Hook in [`src/mod/mouse_look/hook.cpp`](../src/mod/mouse_look/hook.cpp). Needs `mnk_mode` and `mnk_mouse`. |
| `pdr_mouse_sensitivity` | double | `2.0` | Native mouse look: camera turn per mouse count = 0.022 deg x this. Range `0.01`-`100.0`. Independent of the in-game sensitivity option. |
| `pdr_mouse_invert_x` / `pdr_mouse_invert_y` | bool | `false` | Invert native mouse look axes. The in-game Look Up/Down option doesn't apply to it. |
| `pdr_mouse_zoom_scaling` | bool | `true` | Scale native mouse look by `tan(fov/2) / tan(60deg/2)` while zoomed, so the picture moves under the mouse at the same rate. |
| `pdr_mouse_zoom_sensitivity` | double | `1.0` | Extra factor on native mouse look while zoomed in. |
| `pdr_mouse_devices` | bool | `true` | The mouse steers the CamSpy, the hoverbike and the guided Slayer rocket (mouse look hands them over). Code in [`src/mod/pc_controls/`](../src/mod/pc_controls/). |
| `pdr_mouse_device_sensitivity` | double | `1.0` | Steering sensitivity for `pdr_mouse_devices`, range `0.1`-`5.0`. Uses the `pdr_mouse_invert_*` settings. |
| `pdr_menu_mouse` | bool | `true` | Point and click in the game's menus: left click selects, right click goes back, the wheel scrolls, sliders follow a drag. Mouse look lets go of the pointer while a menu is open. |
| `pdr_keyboard_prompts` | bool | `true` | On-screen button prompts (`#A#`, `#RT#`, ...) show the bound keys while the keyboard/mouse is the last device used. |
| `pdr_deadzone_left` / `pdr_deadzone_right` | int | `30` / `30` | In-game stick dead zones, percent, `0`-`30`. `30` keeps the game's own response; smaller values react to smaller stick movements (the SDK's `*_stick_deadzone_percentage` filter is then set to `0`). |
| `pdr_secondary_fire_reset` | bool | `true` | Advanced Control (Rare's 2010 update): `false` keeps each weapon's chosen function where the game would set it back to the primary one. Code in [`src/mod/advanced_control/`](../src/mod/advanced_control/advanced_control.h). |
| `pdr_lock_sight` | bool | `false` | Advanced Control: when not aiming, the crosshair stays in the centre (or on an auto-aim target) instead of swinging as the view turns. |
| `pdr_aim_sensitivity` | int | `-1` | Advanced Control: stick look speed while aiming, `0`-`255` (`128` = the update's default); `-1` keeps this version's fixed speed. Mouse look has its own (`pdr_mouse_zoom_*`). |
| `pdr_southpaw` / `pdr_legacy_controls` / `pdr_swap_triggers` | bool | `false` | Advanced Control controller layouts: Southpaw swaps the sticks; Legacy turns with the left stick, strafes and looks up/down with the right and aims with the left; both together swap only the up/down axes. Swap Triggers trades LT and RT. Only while a gamepad is the device in use, and not in menus or the weapon quick menu. |
| `keybind_*` | string | | Keyboard keys for each controller button / stick direction (comma-separated alternatives, e.g. `"Z,Tab"`; mouse `LMB`, `RMB`, `MMB`, `MB4`, `MB5`, `WheelUp`, `WheelDown`). The checked-in layout: `Q` = X, `E` = Y, `RMB`/`I` = aim (LT), `LMB`/`O` = fire (RT); edit these bindings in [`mapping.toml`](mapping.toml) before starting the game. |
| `bind_third_person` | string | `"V"` | Toggles the third-person camera. Registered by the app in `OnCreateDialogs()`, so it can be rebound here. |

Gamepad button layout itself (DualShock 4, DualSense, Xbox, Switch Pro, ...)
isn't a setting here - SDL auto-detects the controller and maps it to the
Xbox 360 layout the game expects.

## Adding more cvars

Any cvar declared with `REXCVAR_DECLARE` under
`thirdparty/rexglue-sdk/include/rex/**/flags.h` can be added the same way: pick
the file matching its concern (hardware vs. input), add `key = value`. If it
needs to apply before the window/overlays exist (true for everything
currently listed), it belongs in one of these two files loaded from
`OnConfigurePaths`. Hotkeys the app registers itself (`rex::ui::RegisterBind`,
like `bind_third_person`) go in `mapping.toml`; they must be registered before
`OnPostSetup` reloads the files, which is why that happens in `OnCreateDialogs`.
