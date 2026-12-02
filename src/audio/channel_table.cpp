#include <rex/hook.h>
#include <rex/logging.h>

#include "../game/functions.h"
#include "../guest/memory.h"

namespace
{
  constexpr uint32_t kSoundLock = 0x826592B0;
  constexpr uint32_t kSeqPlayer = 0x825F7D1C;

  // pd_snd_init's config.
  constexpr uint32_t kSndConfigChannels = 16; // u16
  // n_alCSPNew's config: three words, then maxChannels.
  constexpr uint32_t kCspConfigMaxChannels = 12; // u16
} // namespace

// pd_snd_create_seq_player(config)
REX_HOOK_RAW(pd_snd_create_seq_player)
{
  const uint32_t config = ctx.r3.u32;

  rex::CallFrame frame(ctx);
  const uint32_t sp = (ctx.r1.u32 - 0x80) & ~0xFu;
  const uint32_t csp_config = sp + 0x50; // above sp: callees build their frames below
  frame.ctx.r1.u64 = sp;
  for (uint32_t i = 0; i < 12; i += 4)
  {
    guest::Store32(base, csp_config + i, guest::Load32(base, config + i));
  }
  guest::Store16(base, csp_config + kCspConfigMaxChannels,
                 guest::Load16(base, config + kSndConfigChannels));
  guest::Store16(base, csp_config + kCspConfigMaxChannels + 2, 0);
  REXLOG_INFO("Sound player: {} channels",
              guest::Load16(base, csp_config + kCspConfigMaxChannels));

  frame.ctx.r3.u64 = kSoundLock;
  pd_naudio_lock(frame.ctx, base);
  frame.ctx.r3.u64 = kSeqPlayer;
  frame.ctx.r4.u64 = csp_config;
  pd_naudio_csp_new(frame.ctx, base);
  frame.ctx.r3.u64 = kSoundLock;
  pd_naudio_unlock(frame.ctx, base);
}
