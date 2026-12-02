// SPDX-License-Identifier: Apache-2.0

#include "berberis/kernel_api/guest_auxv.h"

#include <elf.h>  // AT_NULL

#include <atomic>

namespace berberis {

namespace {

// The kernel ABI vector is (type, value) pairs. Keep a normalised copy so the
// served bytes always end with a complete AT_NULL pair, independent of how the
// loader laid out the guest stack. 64 pairs is far more than any loader emits.
constexpr size_t kMaxWords = 128;
uint64_t g_auxv[kMaxWords];
std::atomic<size_t> g_words{0};

}  // namespace

void SetGuestAuxv(const uint64_t* auxv, size_t words) {
  size_t out = 0;
  for (size_t i = 0; i < words && out + 2 <= kMaxWords; i += 2) {
    uint64_t type = auxv[i];
    uint64_t value = (i + 1 < words) ? auxv[i + 1] : 0;
    g_auxv[out++] = type;
    g_auxv[out++] = (type == AT_NULL) ? 0 : value;
    if (type == AT_NULL) {
      break;
    }
  }
  if (out == 0 || g_auxv[out - 2] != AT_NULL) {
    if (out + 2 > kMaxWords) out = kMaxWords - 2;
    g_auxv[out++] = AT_NULL;
    g_auxv[out++] = 0;
  }
  g_words.store(out, std::memory_order_release);
}

const uint64_t* GetGuestAuxv(size_t* words) {
  size_t n = g_words.load(std::memory_order_acquire);
  *words = n;
  return n == 0 ? nullptr : g_auxv;
}

}  // namespace berberis
