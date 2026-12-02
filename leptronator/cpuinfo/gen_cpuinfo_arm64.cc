// SPDX-License-Identifier: Apache-2.0
//
// Leptronator: writes /system/etc/cpuinfo.arm64.txt, which libnativebridge
// bind-mounts over /proc/cpuinfo in app processes that use the ARM64 native
// bridge, so code that is not translated (Java, x86_64 libraries) sees the
// same ARM64 CPU as guest code. The content comes from the single guest CPU
// model (guest_cpu_features_arm64.h); translated guest code is served the
// same text, with one block per online CPU, by the kernel API emulation.
//
// A static file cannot know the CPU count of the machine it ends up on, so it
// describes a single CPU, like other native bridge implementations' files.

#include <cstdio>

#include "berberis/guest_state/guest_cpu_features_arm64.h"

int main() {
  std::fputs(berberis::arm64::FormatArm64Cpuinfo(1).c_str(), stdout);
  return std::ferror(stdout) ? 1 : 0;
}
