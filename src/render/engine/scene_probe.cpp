#include "scene_probe.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <string_view>

#include <rex/cvar.h>
#include <rex/graphics/title_scene.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/interfaces/graphics.h>

#include "../../game/g_vars.h"
#include "../../game/player.h"
#include "../../game/renderer.h"
#include "../../game_cvars.h"
#include "../../guest/memory.h"
#include "../../mod/third_person/third_person.h"
#include "../single_pass.h"
#include "device_layout.h"
#include "scene_camera.h"

namespace pdr::engine::scene
{
  namespace
  {
    using rex::graphics::title::ScenePoint;

    constexpr uint64_t kMinViewArea = 640 * 360;
    // A command that reads ahead (a run of 4J's 2D commands) may step over a watched address:
    // the first command at or after it counts. The display list after it was built after it.
    constexpr uint32_t kWatchSpan = 0x10000;

    // A camera jump above this (world units, about cm, per frame) restarts the upscaler's history.
    constexpr double kCutDistance = 300.0;
    // Metres per world unit (FSR and DLSS scale hints).
    constexpr float kMetersPerUnit = 0.01f;
    // Third person: the box around Joanna's eyes that moves with the camera (no motion of its
    // own), in world units: radius, below the eyes, above them.
    constexpr double kBodyRadius = 40.0, kBodyBelow = 175.0, kBodyAbove = 30.0;

    bool Reached(uint32_t command, uint32_t watch) { return watch && command - watch < kWatchSpan; }

    enum ResetReason : uint32_t
    {
      kResetNone,
      kResetTeleport,
      kResetControl, // cutscene or camera mode (eyespy, third person) changed
      kResetProjection,
      kResetResume,
    };

    // A frame's display list as the game built it.
    struct Build
    {
      uint32_t views = 0;                    // player views (more than one: split screen)
      uint32_t scene_end = 0, post_end = 0;  // display list addresses
      bool gun = false;                      // scene_end is before the gun's depth clear
      uint32_t queries = 0;                  // the glares' second occlusion queries
      camera::Mtxf world_to_screen{}, perspective{};
      float scale = 0, delta_time = 0;
      uint32_t control = 0; // camera mode, cutscene in bit 31
      bool body = false;    // third person: the body's eyes are known
      math::Vec3 body_eye{};
    };

    std::atomic<bool> enabled{false}, active{false}, stream_changed{false};
    // The display list addresses the running frame waits for (0: none).
    std::atomic<uint32_t> watch_scene_end{0}, watch_post_end{0};
    std::mutex mutex;
    uint8_t *base = nullptr;
    uint64_t frame = 1, session = 0;
    bool stream = false;

    Build next, current;

    // This frame.
    uint64_t marked_view = 0, scene_end_frame = 0, post_end_frame = 0, cancelled_frame = 0;
    bool scene_end_pending = false, post_end_pending = false, frame_end_retry = false;
    uint32_t camera_draws = 0, view_width = 0, view_height = 0;
    std::array<double, 3> frame_eye{};
    float frame_focal = 0; // projection y scale (cot of half the vertical fov)

    // The previous frame's view.
    uint64_t previous_frame = 0;
    std::array<double, 3> previous_eye{};
    float previous_focal = 0, previous_delta = 0;
    uint32_t previous_control = 0;

    // Markers lost for want of room in the ring's reserved space.
    uint64_t ring_skips = 0;

    bool StreamWanted()
    {
      // The GPU plugin's flags, by name (they live in its module).
      const auto frames = rex::cvar::GetFlagByName("native_scene_frames");
      const auto upscaler = rex::cvar::GetFlagByName("native_temporal_upscaler");
      const auto generation = rex::cvar::GetFlagByName("native_frame_generation");
      return frames == "true" || frames == "1" || (!upscaler.empty() && upscaler != "off") ||
             (!generation.empty() && generation != "off");
    }

    bool DebugView()
    {
      const auto debug = rex::cvar::GetFlagByName("native_scene_debug");
      return !debug.empty() && debug != "0";
    }

    void UpdateWatch()
    {
      const bool watching = stream && current.views == 1;
      watch_scene_end.store(watching ? current.scene_end : 0, std::memory_order_relaxed);
      watch_post_end.store(watching ? current.post_end : 0, std::memory_order_relaxed);
      active.store(stream, std::memory_order_release);
    }

    camera::Mtxf LoadMtxf(uint32_t address)
    {
      camera::Mtxf m{};
      for (uint32_t i = 0; i < 16; ++i)
        m[i] = guest::LoadFloat(base, address + i * 4);
      return m;
    }

    uint32_t FrameSize(uint32_t field)
    {
      return guest::Load32(base, pd::renderer::kAddress + field);
    }

    // One marker into the ring's already reserved space. Never relocates the segment, calls a
    // reserve helper or runs title work twice: without room the marker is lost (counted).
    bool Queue(uint32_t device, ScenePoint point, const DeviceSnapshot &state, const camera::Camera *view = nullptr,
               uint32_t reset = kResetNone, const std::array<float, 6> *locked_box = nullptr)
    {
      using namespace rex::graphics::title;
      SceneMarker marker;
      marker.point = point;
      marker.frame = frame;
      marker.session = session;
      marker.device = device;
      marker.source_hash = state.vertex_shader;
      // kView: its viewport. kPostEnd: the whole frame (the HUD-less image is the frame's
      // size, copied 1:1 to the front buffer). Others: the view's.
      if (point == ScenePoint::kView && state.viewport_valid)
      {
        marker.width = state.viewport[2];
        marker.height = state.viewport[3];
      }
      else if (point == ScenePoint::kPostEnd || !view_width)
      {
        marker.width = FrameSize(pd::renderer::kFrameWidth);
        marker.height = FrameSize(pd::renderer::kFrameHeight);
      }
      else
      {
        marker.width = view_width;
        marker.height = view_height;
      }
      if (!marker.width || !marker.height)
        return false;
      if (point == ScenePoint::kLockedVolume)
        marker.locked_box = *locked_box;
      if (point == ScenePoint::kView && !view)
        marker.flags |= kSceneNoFrameGeneration; // a frame without the scene (menus)
      if (point == ScenePoint::kView && view)
      {
        marker.camera.view = view->view;
        marker.camera.projection = view->projection;
        marker.camera.view_projection = view->view_projection;
        marker.flags |= kSceneCamera;
        if (REXCVAR_GET(pdr_engine_scene_auto_opaque))
          marker.flags |= kSceneAutoOpaque; // translucency (reactive) against the opaque scene
        marker.delta_time = current.delta_time;
        marker.meters_per_unit = kMetersPerUnit;
        // The copy to the front buffer is 1:1: the viewport is where the scene appears.
        marker.frame_x = uint16_t(state.viewport[0]);
        marker.frame_y = uint16_t(state.viewport[1]);
        marker.frame_width = uint16_t(state.viewport[2]);
        marker.frame_height = uint16_t(state.viewport[3]);
        if (!current.delta_time)
          marker.flags |= kSceneNoFrameGeneration; // paused
        marker.reset_reason = reset;
        if (reset)
          marker.flags |= kSceneReset;
      }
      const uint32_t cursor = guest::Load32(base, device + kRingCursor);
      const uint32_t safe_end = guest::Load32(base, device + kRingSafeEnd);
      constexpr uint32_t bytes = (uint32_t(kSceneWords) + 1) * 4;
      if ((cursor & 3) || uint64_t(cursor) + bytes > safe_end)
      {
        ++ring_skips;
        return false;
      }
      const auto words = EncodeScene(marker);
      guest::Store32(base, cursor + 4, SceneHeader());
      for (size_t i = 0; i < words.size(); ++i)
        guest::Store32(base, cursor + 8 + uint32_t(i) * 4, words[i]);
      guest::Store32(base, device + kRingCursor, cursor + bytes);
      return true;
    }

    // kView without a camera: the SDK drops the view's scene policy now (menus, split screen).
    void CancelView(uint32_t device)
    {
      if (cancelled_frame == frame)
        return;
      cancelled_frame = frame;
      Queue(device, ScenePoint::kView, SnapshotDevice(base, device));
    }

    uint32_t ResetFor(const camera::Camera &view)
    {
      if (previous_frame + 1 != frame)
        return kResetNone; // a gap: the SDK starts anew by itself
      if (current.control != previous_control)
        return kResetControl;
      if (current.delta_time > 0 && previous_delta == 0)
        return kResetResume;
      double jump = 0;
      for (size_t i = 0; i < 3; ++i)
        jump += (view.eye[i] - previous_eye[i]) * (view.eye[i] - previous_eye[i]);
      if (jump > kCutDistance * kCutDistance)
        return kResetTeleport;
      // A zoom snapping in or out (the sniper's sight), not one moving.
      const float focal = std::abs(view.projection[5]);
      if (previous_focal > 0 && (focal > previous_focal * 1.5f || focal < previous_focal / 1.5f))
        return kResetProjection;
      return kResetNone;
    }

    // Third person: a view-space box around the body, which the camera follows (it keeps its
    // place on screen). World up is y; the box spans the body below the eyes.
    bool BodyVolume(const std::array<float, 12> &view, std::array<float, 6> &box)
    {
      if (!current.body)
        return false;
      std::array<double, 6> bounds = {INFINITY, INFINITY, INFINITY, -INFINITY, -INFINITY, -INFINITY};
      for (int corner = 0; corner < 8; ++corner)
      {
        const double p[3] = {current.body_eye.x + (corner & 1 ? kBodyRadius : -kBodyRadius),
                             current.body_eye.y + (corner & 4 ? kBodyAbove : -kBodyBelow),
                             current.body_eye.z + (corner & 2 ? kBodyRadius : -kBodyRadius)};
        for (size_t row = 0; row < 3; ++row)
        {
          const double v =
              view[row * 4] * p[0] + view[row * 4 + 1] * p[1] + view[row * 4 + 2] * p[2] + view[row * 4 + 3];
          bounds[row] = std::min(bounds[row], v);
          bounds[3 + row] = std::max(bounds[3 + row], v);
        }
      }
      for (size_t i = 0; i < 6; ++i)
      {
        if (!std::isfinite(bounds[i]))
          return false;
        box[i] = float(bounds[i]);
      }
      return true;
    }

    void EndScene(uint32_t device)
    {
      if (Queue(device, ScenePoint::kSceneEnd, SnapshotDevice(base, device)))
      {
        scene_end_frame = frame;
        scene_end_pending = false;
      }
      else
        scene_end_pending = true; // after the next batch, when the ring has room
    }

    void EndPost(uint32_t device)
    {
      if (Queue(device, ScenePoint::kPostEnd, SnapshotDevice(base, device)))
      {
        post_end_frame = frame;
        post_end_pending = false;
      }
      else
        post_end_pending = true;
    }
  } // namespace

  void Initialize(rex::Runtime &runtime)
  {
    std::lock_guard lock(mutex);
    auto *graphics = runtime.graphics_system();
    // The backend takes this protocol or a newer one.
    if (!graphics || graphics->GetTitleSceneProtocolVersion() < rex::graphics::title::kSceneProtocolVersion)
    {
      if (StreamWanted())
        REXLOG_WARN("PD scene: the GPU backend has no scene protocol {} (native plugin on Vulkan only)",
                    rex::graphics::title::kSceneProtocolVersion);
      return;
    }
    if (!render::SinglePass())
    {
      if (StreamWanted())
        REXLOG_WARN("PD scene: no scene stream while the frame is drawn in tiles "
                    "(pdr_render_single_pass = off, or auto with nothing set at start; restart)");
      return;
    }
    base = runtime.virtual_membase();
    stream = StreamWanted();
    session = uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count());
    // The stream follows the consumer while the game runs (F4), from the next frame.
    for (const char *name : {"native_temporal_upscaler", "native_frame_generation", "native_scene_frames"})
      rex::cvar::RegisterChangeCallback(name, [](std::string_view, std::string_view)
                                        { stream_changed.store(true, std::memory_order_release); });
    enabled.store(true, std::memory_order_release);
    UpdateWatch();
    REXLOG_INFO("PD scene: protocol {} enabled, stream {}", rex::graphics::title::kSceneProtocolVersion, stream);
  }

  bool Enabled() { return enabled.load(std::memory_order_relaxed); }

  void OnBuildView(uint32_t gdl)
  {
    if (!Enabled())
      return;
    std::lock_guard lock(mutex);
    if (++next.views > 1)
      return; // split screen: no view this frame
    next.scene_end = next.post_end = gdl; // no gun, no lenses: the HUD comes first
    const uint32_t player = pd::g_vars::CurrentPlayer(base);
    const uint32_t world_to_screen = player ? guest::Load32(base, player + pd::player::kWorldToScreenMtx) : 0;
    const uint32_t perspective = player ? guest::Load32(base, player + pd::player::kPerspectiveMtxf) : 0;
    if (!world_to_screen || !perspective)
      return;
    next.world_to_screen = LoadMtxf(world_to_screen);
    next.perspective = LoadMtxf(perspective);
    next.scale = pd::g_vars::ScaleBgToGfx(base);
    const float update = pd::g_vars::LvUpdate60fReal(base);
    next.delta_time = std::isfinite(update) && update > 0 && update < 15 ? update / 60.0f : 0.0f;
    next.control = guest::Load32(base, player + pd::player::kCameraMode) |
                   (pd::g_vars::InCutscene(base) ? 1u << 31 : 0);
    next.body = third_person::BodyEye(next.body_eye);
  }

  void OnBuildGun(uint32_t gdl)
  {
    if (!Enabled())
      return;
    std::lock_guard lock(mutex);
    if (next.views == 1)
    {
      next.scene_end = gdl;
      next.gun = true;
    }
  }

  void OnBuildSceneEnd(uint32_t gdl)
  {
    if (!Enabled())
      return;
    std::lock_guard lock(mutex);
    if (next.views != 1)
      return;
    if (!next.gun)
      next.scene_end = gdl;
    next.queries = gdl;
  }

  void OnBuildPostEnd(uint32_t gdl)
  {
    if (!Enabled())
      return;
    std::lock_guard lock(mutex);
    if (next.views != 1)
      return;
    // The SDK draws its debug view with the guest's colour write mask, which the glares'
    // depth-only queries leave at 0 when nothing draws after them before the HUD. While a debug
    // view is on, the post-processing ends before them (lenses and fades are not under the
    // view then). The HUD-less image for frame generation does not depend on the mask.
    next.post_end = next.queries && DebugView() ? next.queries : gdl;
  }

  bool Watches(uint32_t command)
  {
    return Reached(command, watch_scene_end.load(std::memory_order_relaxed)) ||
           Reached(command, watch_post_end.load(std::memory_order_relaxed));
  }

  void OnCommand(uint32_t command)
  {
    std::lock_guard lock(mutex);
    const bool scene_end = Reached(command, watch_scene_end.load(std::memory_order_relaxed));
    const bool post_end = Reached(command, watch_post_end.load(std::memory_order_relaxed));
    // Once per frame: the later commands are past it too.
    if (scene_end)
      watch_scene_end.store(0, std::memory_order_relaxed);
    if (post_end)
      watch_post_end.store(0, std::memory_order_relaxed);
    if (!stream || marked_view != frame)
      return;
    const uint32_t device = pd::renderer::Device(base);
    // Triangles still in the batch came before this command: the end follows their draw.
    if (scene_end && scene_end_frame != frame && !scene_end_pending)
    {
      if (pd::renderer::BatchPending(base))
        scene_end_pending = true;
      else
        EndScene(device);
    }
    if (post_end && post_end_frame != frame && !post_end_pending)
    {
      if (scene_end_pending || pd::renderer::BatchPending(base))
        post_end_pending = true;
      else
        EndPost(device);
    }
  }

  void AfterBatch(uint32_t device)
  {
    if (!active.load(std::memory_order_acquire))
      return;
    std::lock_guard lock(mutex);
    if (!stream)
      return;
    if (scene_end_pending)
      EndScene(device);
    if (post_end_pending && !scene_end_pending)
      EndPost(device);
    if (!current.views || scene_end_frame == frame || scene_end_pending)
      return; // no player view in this display list (menus), or the scene is over
    if (current.views > 1)
    {
      CancelView(device);
      return;
    }
    // World draws: 4J's world shaders with the world's depth range (not the gun or the HUD).
    const DeviceSnapshot state = SnapshotDevice(base, device);
    if (!pd::renderer::WorldVertexShader(base, state.vertex_shader) || !(state.min_clip > 0.5f))
      return;
    if (!state.viewport_valid || state.Area() < kMinViewArea)
      return;
    // kView on the 1st, 8th and 32nd world draw, and on each until one is placed: a later one
    // replaces an earlier one in the SDK, one it refuses (a draw it skipped) keeps the earlier.
    const uint32_t index = ++camera_draws;
    if (marked_view == frame && index != 8 && index != 32)
      return;
    camera::Camera view;
    if (!camera::Build(current.world_to_screen, current.perspective, current.scale, view))
      return;
    // Every attempt carries the reset: the SDK keeps the frame's last accepted kView.
    const uint32_t reset = ResetFor(view);
    if (!Queue(device, ScenePoint::kView, state, &view, reset))
      return;
    // The body's box belongs to this view (a later kView replaces the view, boxes and all).
    if (std::array<float, 6> box{}; BodyVolume(view.view, box))
      Queue(device, ScenePoint::kLockedVolume, state, nullptr, kResetNone, &box);
    if (marked_view == frame)
      return;
    marked_view = frame;
    view_width = state.viewport[2];
    view_height = state.viewport[3];
    frame_eye = view.eye;
    frame_focal = std::abs(view.projection[5]);
  }

  void BeforeFrameEnd(uint32_t device)
  {
    if (!active.load(std::memory_order_acquire))
      return;
    std::lock_guard lock(mutex);
    if (!stream || marked_view != frame)
      return;
    // No HUD in the display list (cutscenes) or a lost marker: the frame as it is.
    if (scene_end_frame != frame)
      EndScene(device);
    if (post_end_frame != frame)
      EndPost(device);
    scene_end_pending = post_end_pending = false;
  }

  void BeforeSwap(uint32_t device)
  {
    if (!active.load(std::memory_order_acquire))
      return;
    std::lock_guard lock(mutex);
    if (!stream)
      return;
    // No usable camera this frame: drop the scene policy now rather than drawing a menu at
    // the scene's scale for thirty swaps.
    if (marked_view != frame)
      CancelView(device);
    const uint64_t skips = ring_skips;
    if (!Queue(device, ScenePoint::kFrameEnd, SnapshotDevice(base, device)) && ring_skips != skips)
      frame_end_retry = true;
  }

  void OnSwap(uint32_t device)
  {
    if (!Enabled())
      return;
    std::lock_guard lock(mutex);
    // The frame end the full segment refused: the swap has submitted it. It arms the next
    // frame's jitter and object motion.
    if (frame_end_retry)
    {
      frame_end_retry = false;
      if (stream)
        Queue(device, ScenePoint::kFrameEnd, SnapshotDevice(base, device));
    }
    if (stream && marked_view == frame)
    {
      previous_frame = frame;
      previous_eye = frame_eye;
      previous_focal = frame_focal;
      previous_delta = current.delta_time;
      previous_control = current.control;
    }
    ++frame;
    current = next;
    next = {};
    camera_draws = 0;
    scene_end_pending = post_end_pending = false;
    if (stream_changed.exchange(false, std::memory_order_acq_rel) && stream != StreamWanted())
    {
      // A new stream starts with a history reset (the SDK sees a frame gap).
      stream = !stream;
      REXLOG_INFO("PD scene: stream {}", stream ? "on" : "off");
    }
    UpdateWatch();
  }

  void Shutdown()
  {
    if (!enabled.exchange(false, std::memory_order_acq_rel))
      return;
    std::lock_guard lock(mutex);
    watch_scene_end.store(0, std::memory_order_relaxed);
    watch_post_end.store(0, std::memory_order_relaxed);
    active.store(false, std::memory_order_release);
    base = nullptr;
  }
} // namespace pdr::engine::scene
