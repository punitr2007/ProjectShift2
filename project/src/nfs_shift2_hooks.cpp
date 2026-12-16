// nfs_shift2 - ReXGlue Recompiled Project

#include "generated/default/nfs_shift2_funcs.h"

#include <atomic>
#include <cctype>
#include <string>

#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>

std::atomic<bool> g_shift2_skip_intro_movies{true};

namespace {

constexpr u32 kBinkFromMemoryFlag = 0x04000000u;

std::string ReadGuestPathNormalized(u8* base, u32 guest_addr) {
  if (guest_addr == 0) {
    return {};
  }
  const char* raw = reinterpret_cast<const char*>(REX_RAW_ADDR(guest_addr));
  std::string out;
  out.reserve(64);
  for (size_t i = 0; i < 260; ++i) {
    const unsigned char c = static_cast<unsigned char>(raw[i]);
    if (c == '\0') {
      break;
    }
    char ch = static_cast<char>(std::tolower(c));
    if (ch == '\\') {
      ch = '/';
    }
    out.push_back(ch);
  }
  return out;
}

bool ShouldSkipMoviePath(const std::string& normalized_path) {
  if (normalized_path.empty()) {
    return false;
  }
  // Keep frontend menu backgrounds, loading spinners, and Press Start transitions intact.
  if (normalized_path.find("femovies/") != std::string::npos) {
    return false;
  }
  // Skip full-screen startup/intro/career/unlock Bink movies under Movies/.
  return normalized_path.find("movies/") != std::string::npos;
}

}  // namespace

// Hook BinkOpen(const char* name_or_mem, u32 flags) so full-screen intro/cutscene
// .bik movies fail cleanly on open while FEMovies UI loops continue normally.
// BinkPlayer (sub_829C7570) and VideoPlayer (sub_829C7940) treat a null BINK*
// handle as invalid/finished, freeing the player cleanly and advancing game state.
REX_HOOK_RAW(sub_832A1ED8) {
  if (g_shift2_skip_intro_movies.load(std::memory_order_relaxed) &&
      (ctx.r4.u32 & kBinkFromMemoryFlag) == 0 && ctx.r3.u32 != 0) {
    const std::string path = ReadGuestPathNormalized(base, ctx.r3.u32);
    if (ShouldSkipMoviePath(path)) {
      REXSYS_INFO("Skipping Shift 2 movie: {}", path);
      ctx.r3.u64 = 0;
      return;
    }
    if (!path.empty()) {
      REXSYS_INFO("Playing Shift 2 movie: {}", path);
    }
  }
  __imp__sub_832A1ED8(ctx, base);
}

