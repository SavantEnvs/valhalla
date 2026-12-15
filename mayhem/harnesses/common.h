// Shared setup for the valhalla harnesses: silence logging once (read-only afterwards).
#pragma once
#include <valhalla/midgard/logging.h>

namespace fuzz_common {
inline void quiet_logging() {
  static bool done = [] {
    valhalla::midgard::logging::Configure({{"type", ""}});
    return true;
  }();
  (void)done;
}
} // namespace fuzz_common
