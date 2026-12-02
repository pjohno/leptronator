// SPDX-License-Identifier: Apache-2.0
//
// Leptronator: the guest process's auxiliary vector, as built for the guest
// main thread by the guest loader (guest_loader/<arch>/guest_loader_arch.cc).
// Guest getauxval() reads the same vector through the guest libc; this
// registry lets the kernel API serve it as the guest's /proc/self/auxv, so
// both views agree. The vector lives on the guest main thread's stack, which
// is never unmapped (GuestThread::DisallowStackUnmap), and its pointer values
// (AT_RANDOM, AT_EXECFN, AT_PHDR...) are valid addresses in this process.

#ifndef BERBERIS_KERNEL_API_GUEST_AUXV_H_
#define BERBERIS_KERNEL_API_GUEST_AUXV_H_

#include <cstddef>
#include <cstdint>

namespace berberis {

// Records the guest auxiliary vector: `words` 64-bit words in (type, value)
// pairs, ending with AT_NULL. A trailing AT_NULL without a value word is
// accepted. Called once per process, before guest code runs.
void SetGuestAuxv(const uint64_t* auxv, size_t words);

// The recorded vector as complete (type, value) pairs up to and including the
// AT_NULL pair, or nullptr/0 if none was recorded (e.g. host unit tests).
const uint64_t* GetGuestAuxv(size_t* words);

}  // namespace berberis

#endif  // BERBERIS_KERNEL_API_GUEST_AUXV_H_
