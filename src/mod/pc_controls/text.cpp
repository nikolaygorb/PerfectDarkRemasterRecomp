#include "pc_controls.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include <rex/cvar.h>
#include <rex/runtime.h>

#include "../../game_cvars.h"
#include "game_state.h"

namespace pc_controls
{
  namespace
  {
    std::string Trim(std::string_view value)
    {
      const auto first = value.find_first_not_of(" \t\r");
      if (first == std::string_view::npos) return {};
      return std::string(value.substr(first, value.find_last_not_of(" \t\r") - first + 1));
    }

    std::string BindingLabel(std::string_view value)
    {
      std::string result;
      size_t start = 0;
      do
      {
        const size_t comma = value.find(',', start);
        const std::string key = Trim(value.substr(start, comma == value.npos ? value.npos : comma - start));
        if (!key.empty())
        {
          if (!result.empty()) result += " / ";
          result += key;
        }
        if (comma == value.npos) break;
        start = comma + 1;
      } while (start <= value.size());
      return result.empty() ? "Unbound" : result;
    }
  }

  uint32_t TextFor(uint8_t *base, uint32_t text)
  {
    const uint32_t user = rex::input::KeyboardUser();
    if (!text || !REXCVAR_GET(pdr_keyboard_prompts) || !KeyboardPrompts(user)) return text;
    if (!MenuActive() && pd::g_vars::PlayerCount(base) > 1 && pd::g_vars::CurrentPlayer(base) != MousePlayer(base)) return text;
    auto *memory = rex::Runtime::instance()->memory();
    auto *heap = memory->LookupHeap(text);
    rex::memory::HeapAllocationInfo region{};
    if (!heap || !heap->QueryRegionInfo(text, &region) ||
        !(region.state & rex::memory::kMemoryAllocationCommit) || !(region.protect & rex::memory::kMemoryProtectRead)) return text;
    const size_t limit = size_t(std::min<uint64_t>(4096, uint64_t(region.base_address) + region.region_size - text));
    const char *source = reinterpret_cast<const char *>(base + text);
    const auto *end = static_cast<const char *>(std::memchr(source, 0, limit));
    if (!end || !std::memchr(source, '#', size_t(end - source))) return text;

    struct Token { const char *text, *binding; };
    static constexpr Token tokens[] = {
        {"#A#", "keybind_a"}, {"#B#", "keybind_b"}, {"#X#", "keybind_x"}, {"#Y#", "keybind_y"},
        {"#Q#", "keybind_left_shoulder"}, {"#LB#", "keybind_left_shoulder"},
        {"#SFR#", "keybind_right_shoulder"}, {"#RB#", "keybind_right_shoulder"},
        {"#LT#", "keybind_left_trigger"}, {"#RT#", "keybind_right_trigger"},
        {"#LS#", "keybind_lstick_press"}, {"#RS#", "keybind_rstick_press"}, {"#BK#", "keybind_back"}};
    std::string signature;
    for (const auto &token : tokens) signature += rex::cvar::GetFlagByName(token.binding) + '\n';
    struct Entry { std::string source, signature; uint32_t buffer = 0; };
    static std::mutex cache_mutex;
    std::lock_guard lock(cache_mutex);
    static std::unordered_map<uint32_t, Entry> cache;
    auto it = cache.find(text);
    // Keep memory bounded. Returned pointers stay valid for the lifetime of the
    // title; a rebind updates the existing buffer rather than leaking a new one.
    if (it == cache.end())
    {
      if (cache.size() == 512) return text;
      it = cache.emplace(text, Entry{}).first;
    }
    auto &entry = it->second;
    if (entry.buffer && entry.signature == signature && entry.source == std::string_view(source, size_t(end - source))) return entry.buffer;
    std::string converted(source, end);
    for (const auto &token : tokens)
    {
      const std::string replacement = "[" + BindingLabel(rex::cvar::GetFlagByName(token.binding)) + "]";
      size_t at = 0;
      while ((at = converted.find(token.text, at)) != converted.npos)
      {
        converted.replace(at, std::strlen(token.text), replacement);
        at += replacement.size();
      }
    }
    if (converted.size() >= 4096) return text;
    if (!entry.buffer) entry.buffer = memory->SystemHeapAlloc(4096);
    if (!entry.buffer) return text;
    std::memcpy(base + entry.buffer, converted.c_str(), converted.size() + 1);
    entry.source.assign(source, end);
    entry.signature = std::move(signature);
    return entry.buffer;
  }
}
