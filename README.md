# Perfect Dark Remaster Recompilation

<div align="center">
  <img src="assets/icon.png" alt="Perfect Dark Remaster Recomp" width="480">
</div>

A static recompilation of **Perfect Dark Remaster** (Xbox 360, 2010, Title ID `584109C2`)
to native PC, built on the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk).
The game's PowerPC code is translated into C++ and compiled. There is no emulator.

> This project is not affiliated with Microsoft, Rare or 4J. It contains no game
> files: you need your own legally owned copy of the game.

## Status

- Playable on Windows x64. Codegen runs clean: 15 032 functions from
  `default.xex`.
- Two renderers (`gpu_plugin` in `hardware.toml`): `native`, the SDK's Vulkan
  renderer (early; memexport and tessellated draws are skipped, as checked in),
  and `xenos`, the Xenos GPU emulation on Direct3D 12, Vulkan or the
  experimental Direct3D 11 (`graphics_backend`), to fall back to.
- Keyboard and mouse with native mouse look, mouse in menus.
- Local split-screen, enabled for 2 players (`max_local_users`), see
  [`settings/split-screen.md`](settings/split-screen.md). Online multiplayer is
  not implemented.
- A launcher (`perfectdarkremasterrecomp_launcher.exe`) to pick the main
  settings and start the game.

## Project completion

The project has reached its intended final state and is playable from start to finish.

As a personal hobby project, it is maintained on a best-effort basis, with fixes and improvements made as time permits.

Bug reports are welcome. Please follow the README instructions before reporting an issue and include relevant logs, reproduction steps, and system specifications. Individual technical support is not provided.

## Requirements

- CMake 3.25+, Ninja, and Clang/LLVM. MSVC alone won't build this.
- The game's files, extracted from your disc or ISO with
  [XBLA-Extract](https://github.com/ryzendew/XBLA-Extract) or
  [extract-xiso](https://github.com/XboxDev/extract-xiso/releases).

## Game data installation

Copy the extracted files into `assets/` (gitignored), so `default.xex` sits at
`assets/default.xex` alongside `DataFiles/` and the rest.

## Build

1. Clone the repo with its submodule. The ReXGlue SDK is built from source
   (`thirdparty/rexglue-sdk`).

   ```
   git clone --recursive <repo-url>
   ```

   If you already cloned without it, run `git submodule update --init --recursive`.
2. Build:

   ```
   cmake --preset win-amd64-relwithdebinfo
   cmake --build --preset win-amd64-relwithdebinfo
   ```

   There are also release and debug presets, and Linux, macOS and ARM64 ones
   (`linux-amd64-*`, `win-arm64-*`, `mac-*`); only Windows x64 is tested.
   Codegen (`default.xex` → `generated/`) runs automatically as part of the
   build, again when the manifest, `patches.toml` or the `.xex` change.
   Optional: `-DREXGLUE_RECOMP_ISA=x86-64-v3` builds the generated code for
   newer CPUs.

## Run

```
out\build\win-amd64-relwithdebinfo\perfectdarkremasterrecomp.exe
```

Game files are found in `<repo>/assets` automatically; use `--game_data_root`
to point somewhere else. Logs go to `out\build\<preset>\logs\`.

Or start the launcher next to it:

```
out\build\win-amd64-relwithdebinfo\perfectdarkremasterrecomp_launcher.exe
```

It edits `settings/hardware.toml` and `settings/mapping.toml` in place (only
the changed lines), starts the game, and reopens with Safe mode if the game
crashes. Its page for this game is [`launcher/launcher.toml`](launcher/launcher.toml);
the format is described in the SDK's `docs/launcher.md`.

## Configuration

All settings live in [`settings/`](settings/README.md) and are loaded at
startup. CLI flags and `REX_*` environment variables override them. Restart the
game after editing the files.

| File | What it covers |
|---|---|
| `hardware.toml` | renderer (`gpu_plugin`, `graphics_backend`), upscaling, window, vsync, language (`user_language`), local players (`max_local_users`, `keyboard_own_player`), `pdr_*` gameplay and accessibility options |
| `mapping.toml` | input backend, keyboard and mouse bindings, `pdr_mouse_*`, mod hotkeys |

All SDK rendering options are described in [`settings/faq.md`](settings/faq.md).

## Mods

- **Frame rate** — the game clock advances at least one 60 Hz frame per pass of
  the main loop, so without vsync it ran faster the higher the frame rate. It
  now follows real time, and `pdr_target_fps` (30-240, default 60; **Framerate
  limit** in the launcher) caps the frame rate with and without vsync. Code in
  [`src/timing/`](src/timing/variable_timestep.cpp).
- **Ultrawide** — with an ultrawide `resolution` the world shows more at the
  sides, up to 32:9; HUD and menus stay 16:9 in the centre. `display_aspect`
  (**Aspect ratio** in the launcher) is `auto`, `original` (16:9) or a fixed
  ratio, and changes while the game runs. Code in
  [`src/render/ultrawide/`](src/render/ultrawide/layout.h).
- **Mouse look and PC controls** — the mouse turns the camera directly; menus
  work with the mouse, keyboard keys show in on-screen prompts, stick dead
  zones are below the game's 30%. Code in [`src/mod/`](src/mod/).
- **Upscalers and frame generation** — on the native renderer, FSR 3/4, XeSS
  and DLSS upscale the 3D scene with its depth and motion, and FSR / DLSS frame
  generation runs in the game. The frame is then drawn in one 720p pass instead
  of the game's four 1080p strips (`pdr_render_single_pass`). Options in
  [`settings/faq.md`](settings/faq.md); code in [`src/render/engine/`](src/render/engine/scene_probe.h).
- **Third-person camera** — camera behind Joanna, solo play, toggle with `V`.
  See [`src/mod/third_person/README.md`](src/mod/third_person/README.md).
- **Accessibility** — `pdr_view_bob`, `pdr_cutscene_skip`,
  `pdr_default_auto_aim`; small in-function changes emitted as mid-asm hooks
  from [`patches.toml`](patches.toml).
- **Fixes** — no hang on mission restart (empty audio event queue), no random
  crash or black screen at start-up and level loads (the sound player's
  channel table was sized from an uninitialized value and overran the heap,
  [`src/audio/`](src/audio/channel_table.cpp)), the
  xenia-canary texture noise fix, Combat Simulator / Co-Operative /
  Counter-Operative opening instead of closing after "Please wait" (profile
  sign-in order, [`src/platform/`](src/platform/signin_ui.cpp)), and an
  optional skip of the Xbox LIVE prompt (`pdr_skip_live_prompt`).
- **Skip intro** — `pdr_skip_intro` starts at the menu, without the Rare and
  Perfect Dark logos. Code in [`src/platform/`](src/platform/skip_intro.cpp).
- **Language** — `user_language` in `hardware.toml` (1 English, 2 Japanese,
  3 German, 4 French, 5 Spanish, 6 Italian).

## Development notes

- Reverse-engineering scripts for the game image and the generated code are in
  [`tools/re/`](tools/re/README.md). The game is 4J's port of the N64 code, so
  the [n64decomp/perfect_dark](https://github.com/n64decomp/perfect_dark)
  decompilation applies and names the functions.
- Set `dev_debug_runtime = true` to stub every unknown function and log
  missing ones to `logs/stub_sweep.txt` and `logs/missed_functions.txt`.

## Credits

- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk), whose runtime is
  derived from [Xenia](https://github.com/xenia-project/xenia)
- [xenia-canary/game-patches](https://github.com/xenia-canary/game-patches),
  the source of the texture noise fix
- [Perfect Dark XBLA PC Recomp](https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp)
  by CaiusCodes (The Unlicense), the source of the PC controls (mouse in menus,
  keyboard prompts, mouse steering of the CamSpy, hoverbike and rocket, stick
  dead zones, cutscene skip), the view bob and auto-aim options, the start-up
  skip idea, the unlock options and the 2010 update's options (N64
  explosions, Advanced Control)
- [n64decomp/perfect_dark](https://github.com/n64decomp/perfect_dark) (MIT,
  Ryan Dwyer), the N64 decompilation behind the function names; not included
  in this repo
- [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB), for
  `settings/gamecontrollerdb.txt` (zlib license)
- [XBLA-Extract](https://github.com/ryzendew/XBLA-Extract) and
  [extract-xiso](https://github.com/XboxDev/extract-xiso), for dumping the game
- Chakra Petch, the launcher's font (SIL OFL 1.1, see
  [`launcher/fonts/`](launcher/fonts/README.md))

## License

MIT. See [LICENSE](LICENSE). This applies to this project's own code only, not
to the game or its assets.
