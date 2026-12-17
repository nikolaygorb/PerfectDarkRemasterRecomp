// functions.h - Guest functions the host calls or hooks.
//
// Names come from function_names.toml (generated), so they read
// pd_<module>_<function>. A hook defines pd_<name> with REX_HOOK_RAW and
// reaches the original through __imp__pd_<name>. Arguments are given as the game
// passes them (r3, r4, ...).
#pragma once

#include <rex/hook.h>

// player
REX_EXTERN(__imp__pd_player_remove_chr_body);   // ()
REX_EXTERN(__imp__pd_player_tick_third_person); // (prop)
REX_EXTERN(__imp__pd_player_move_camera_from_pos_rooms); // (pos, up, look, basepos, baserooms)
REX_EXTERN(__imp__pd_player_choose_third_person_animation); // (chr, crouchpos, ...)
REX_EXTERN(pd_player_tick_chr_body);            // ()
REX_EXTERN(__imp__pd_player_render_hud);        // (gdl) -> gdl: the gun, lenses and HUD of a view
REX_EXTERN(__imp__pd_player_render_health_bar); // (gdl) -> gdl
REX_EXTERN(__imp__pd_player_get_aspect_ratio);  // () -> f1: the view's width / height

// lv, vi: a frame's display list, the camera's frustum
REX_EXTERN(__imp__pd_lv_render);           // (gdl) -> gdl
REX_EXTERN(pd_vi_set_fov_aspect_and_size); // (f1 fovy, f2 aspect, r5 width, r6 height)

// move: the player's movement and view
REX_EXTERN(__imp__pd_move_process_input); // (allowc1x, allowc1y, allowc1buttons, ignorec2)

// playermgr: the body's held weapon
REX_EXTERN(pd_playermgr_delete_weapon); // (hand)
REX_EXTERN(pd_playermgr_create_weapon); // (hand)

// gun: the first-person weapon
REX_EXTERN(__imp__pd_gun_render);    // (&gdl)
REX_EXTERN(__imp__pd_gun_draw_hud);   // (gdl) -> gdl: ammo, weapon function
REX_EXTERN(__imp__pd_gun_draw_sight); // (gdl) -> gdl: the crosshair
REX_EXTERN(pd_gun_get_weapon_num);   // (hand) -> weapon
REX_EXTERN(pd_gun_free_gun_mem);     // () gunmemowner = FREE

// 2D over a view or the frame
REX_EXTERN(__imp__pd_sight_draw_target_box);    // (gdl, target, label, time) -> gdl
REX_EXTERN(__imp__pd_hudmsg_hudmsgs_render);    // (gdl) -> gdl: messages, subtitles, timers
REX_EXTERN(__imp__pd_training_render_hud);      // (gdl) -> gdl
REX_EXTERN(__imp__pd_view_draw_eyespy_metrics); // (gdl) -> gdl: the CamSpy's readouts
REX_EXTERN(__imp__pd_view_draw_ir_binoculars);  // (gdl) -> gdl: black around the IR scanner's eyepieces
REX_EXTERN(__imp__pd_menu_render);              // (gdl) -> gdl
REX_EXTERN(__imp__pd_credits_draw);             // (gdl) -> gdl

// artifact / zbuf: light glares, tested with occlusion queries
REX_EXTERN(pd_artifact_tick);                  // ()
REX_EXTERN(__imp__pd_zbuf_save_artifact_depths); // (gdl) -> gdl, gun_render before the gun
REX_EXTERN(pd_zbuf_save_artifact_depths_late); // (gdl, aftergun) -> gdl
REX_EXTERN(__imp__pd_zbuf_save_artifact_depths_late);
REX_EXTERN(__imp__pd_artifact_query_visible);  // (pool, query) -> 1 visible, 0 occluded, -1 pending

// model
REX_EXTERN(pd_model_get_anim_num);  // (model) -> animnum
REX_EXTERN(pd_model_set_animation); // (model, animnum, flip; f1 startframe, f2 speed, f3 merge)

// portal / collision
REX_EXTERN(pd_portal_find_rooms); // (from, to, fromrooms, finalrooms, throughrooms, maxthrough)
REX_EXTERN(pd_collision_test_los_oobok_findclosest); // (from, fromrooms, to, types, geoflags)

// naudio: the N64 audio library
REX_EXTERN(__imp__pd_naudio_evtq_next_event); // (lock, evtq, evt) -> microseconds until evt
REX_EXTERN(pd_naudio_csp_new);                 // (seqp, config): n_alCSPNew
REX_EXTERN(pd_naudio_lock);                    // (lock)
REX_EXTERN(pd_naudio_unlock);                  // (lock)

// snd
REX_EXTERN(__imp__pd_snd_create_seq_player); // (config)

// platform (4J): profiles, sign-in, system message boxes
REX_EXTERN(__imp__pd_platform_show_message_box); // (box, title, text, button1, button2, user)
REX_EXTERN(__imp__pd_platform_show_signin_ui);   // (platform)

// unlocks: multiplayer features, cheats
REX_EXTERN(__imp__pd_mplayer_is_feature_unlocked); // (feature) -> bool
REX_EXTERN(__imp__pd_cheats_is_unlocked);          // (cheat) -> bool

// title: the start-up screens (legal, logos) before the menu
REX_EXTERN(__imp__pd_title_tick); // ()

// xdk
REX_EXTERN(__imp__pd_xdk_ring_space_poll); // () -> nonzero while the ring has no space
