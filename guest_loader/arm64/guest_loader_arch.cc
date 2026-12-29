/*
 * Copyright (C) 2026 utzcoz
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * Modified by The Leptronator contributors for Android 14 (API 34); see the Git history for the changes.
 */

#include "guest_loader_impl.h"

#include <sys/auxv.h>
#include <cstdint>
#include <cstring>

#include "berberis/base/bit_util.h"  // AlignDown
#include "berberis/calling_conventions/calling_conventions_arm64.h"
#include "berberis/guest_state/guest_addr.h"
#include "berberis/guest_state/guest_cpu_features_arm64.h"  // Leptronator
#include "berberis/kernel_api/guest_auxv.h"  // Leptronator
#include "berberis/kernel_api/exec_emulation.h"  // DemangleGuestEnvp

namespace berberis {

const char* kAppProcessRelativePath = "arm64/app_process64";
const char* kPtInterpRelativePath = "arm64/linker64";
const char* kVdsoRelativePath = "arm64/libnative_bridge_vdso.so";
const char* kProxyPrefix = "libberberis_proxy_";

GuestAddr InitKernelArgs(GuestAddr guest_sp,
                         size_t argc,
                         const char* argv[],
                         char* envp[],
                         GuestAddr linker_base_addr,
                         GuestAddr main_executable_entry_point,
                         GuestAddr phdr,
                         size_t phdr_count,
                         GuestAddr ehdr_vdso,
                         const uint8_t (*random_bytes)[16]) {
  // Leptronator: AT_HWCAP/AT_HWCAP2 come from the single guest CPU model
  // (guest_cpu_features_arm64.h), which /proc/cpuinfo and MIDR_EL1 share.

  // Bionic linker_main passes AT_EXECFN's string to __libc_shared_globals's
  // init_progname; the riscv64 path also doesn't set it, but providing the
  // executable path here matches what the kernel would set on a real exec().
  const char* execfn = (argc > 0 && argv[0] != nullptr) ? argv[0] : "<guest>";

  // Leptronator: like the kernel, place AT_RANDOM's 16 bytes on the new
  // process's own stack. `random_bytes` lives in the caller's host stack
  // frame; for apps the guest main thread's host thread exits after
  // initialisation (AppProcessPostInit), unmapping that frame, which left
  // getauxval(AT_RANDOM) and /proc/self/auxv pointing at freed memory (the Go
  // runtime reads it at start-up and crashed). The guest main thread's stack
  // is never unmapped (GuestThread::DisallowStackUnmap), so this copy lives
  // as long as the process. argv[0] (AT_EXECFN) and envp are process-lifetime
  // already.
  guest_sp -= sizeof(*random_bytes);
  uint8_t* guest_random = ToHostAddr<uint8_t>(guest_sp);
  memcpy(guest_random, *random_bytes, sizeof(*random_bytes));

  const uint64_t auxv[] = {
      AT_HWCAP,      arm64::kGuestHwcap,
      arm64::kAtHwcap2, arm64::kGuestHwcap2,
      AT_RANDOM,     ToGuestAddr(guest_random),
      AT_SECURE,     false,
      AT_BASE,       linker_base_addr,
      AT_PHDR,       phdr,
      AT_PHENT,      sizeof(Elf64_Phdr),
      AT_PHNUM,      phdr_count,
      AT_ENTRY,      main_executable_entry_point,
      AT_PAGESZ,     static_cast<uint64_t>(sysconf(_SC_PAGESIZE)),
      AT_CLKTCK,     static_cast<uint64_t>(sysconf(_SC_CLK_TCK)),
      AT_SYSINFO_EHDR, ehdr_vdso,
      AT_UID,        getuid(),
      AT_EUID,       geteuid(),
      AT_GID,        getgid(),
      AT_EGID,       getegid(),
      AT_EXECFN,     reinterpret_cast<uint64_t>(execfn),
      AT_NULL,
  };

  size_t envp_count = 0;  // number of environment variables + nullptr
  while (envp[envp_count++] != nullptr) {
  }

  guest_sp -= sizeof(uint64_t) +               // argc
              sizeof(uint64_t) * (argc + 1) +  // argv + nullptr
              sizeof(uint64_t) * envp_count +  // envp + nullptr
              sizeof(auxv);                    // auxv
  guest_sp = AlignDown(guest_sp, arm64::CallingConventions::kStackAlignmentBeforeCall);

  uint64_t* curr = ToHostAddr<uint64_t>(guest_sp);

  // argc
  *curr++ = argc;

  // argv
  for (size_t i = 0; i < argc; ++i) {
    *curr++ = reinterpret_cast<uint64_t>(argv[i]);
  }
  *curr++ = kNullGuestAddr;

  // envp
  curr = reinterpret_cast<uint64_t*>(DemangleGuestEnvp(reinterpret_cast<char**>(curr), envp));

  // auxv
  memcpy(curr, auxv, sizeof(auxv));
  // Leptronator: this process's guest auxiliary vector, served to the guest
  // as /proc/self/auxv (pointers in it are valid guest addresses here).
  SetGuestAuxv(curr, sizeof(auxv) / sizeof(auxv[0]));

  return guest_sp;
}

}  // namespace berberis
