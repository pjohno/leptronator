/*
 * Copyright (C) 2023 The Android Open Source Project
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

#include "berberis/runtime_primitives/crash_reporter.h"

#include <sys/syscall.h>  // SYS_rt_tgdigqueueinfo
#include <unistd.h>       // syscall

#include <csignal>

// region digitalis - logcat dump on entry to HandleFatalSignal
#if defined(__ANDROID__)
#include <android/log.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/uio.h>
#include <ucontext.h>
#endif
// endregion

#include "berberis/base/gettid.h"
#include "berberis/base/tracing.h"
#include "berberis/instrument/crash.h"

namespace berberis {

namespace {

struct sigaction g_orig_action[NSIG];

#if defined(__ANDROID__)
// Leptronator: reads one word without faulting (the crash may come from a
// wild pointer, so the stack and frame chain cannot be trusted).
bool SafeReadWord(uintptr_t addr, uintptr_t* value) {
  // write() from an unreadable address fails with EFAULT instead of faulting,
  // and works under app seccomp policies (process_vm_readv may be blocked).
  static int fds[2] = {-1, -1};
  if (addr == 0 || (fds[0] < 0 && syscall(SYS_pipe2, fds, O_CLOEXEC | O_NONBLOCK) != 0)) {
    return false;
  }
  if (syscall(SYS_write, fds[1], reinterpret_cast<void*>(addr), sizeof(*value)) !=
      static_cast<long>(sizeof(*value))) {
    return false;
  }
  return syscall(SYS_read, fds[0], value, sizeof(*value)) == static_cast<long>(sizeof(*value));
}

void LogHostFrame(const char* what, int index, uintptr_t pc) {
  Dl_info info{};
  if (pc != 0 && dladdr(reinterpret_cast<void*>(pc), &info) && info.dli_fname != nullptr) {
    __android_log_print(ANDROID_LOG_ERROR, "berberis", "  %s #%02d pc 0x%lx %s+0x%lx (%s+0x%lx)",
                        what, index, static_cast<unsigned long>(pc), info.dli_fname,
                        static_cast<unsigned long>(pc - reinterpret_cast<uintptr_t>(info.dli_fbase)),
                        info.dli_sname ? info.dli_sname : "?",
                        static_cast<unsigned long>(info.dli_saddr ? pc - reinterpret_cast<uintptr_t>(info.dli_saddr) : 0));
  } else {
    __android_log_print(ANDROID_LOG_ERROR, "berberis", "  %s #%02d pc 0x%lx (not in a loaded library)",
                        what, index, static_cast<unsigned long>(pc));
  }
}

// Leptronator: host-side backtrace for fatal signals. The word at RSP is the
// return address when the fault is a call to a bad target (RIP == si_addr);
// the RBP chain covers frame-pointer code. Debuggerd does not always run in
// Lepton containers, so this is often the only native backtrace available.
void LogHostBacktrace(const ucontext_t* uc) {
  uintptr_t rip = uc->uc_mcontext.gregs[REG_RIP];
  uintptr_t rsp = uc->uc_mcontext.gregs[REG_RSP];
  uintptr_t rbp = uc->uc_mcontext.gregs[REG_RBP];
  LogHostFrame("rip", 0, rip);
  uintptr_t top;
  if (SafeReadWord(rsp, &top)) {
    LogHostFrame("[rsp]", 0, top);
  }
  for (int i = 1; i < 32 && rbp != 0; ++i) {
    uintptr_t next_rbp;
    uintptr_t ret;
    if (!SafeReadWord(rbp, &next_rbp) || !SafeReadWord(rbp + sizeof(uintptr_t), &ret) || ret == 0) {
      break;
    }
    LogHostFrame("rbp", i, ret);
    if (next_rbp <= rbp) {
      break;  // frame chain must grow towards higher addresses
    }
    rbp = next_rbp;
  }
}
#endif  // defined(__ANDROID__)

}  // namespace

void HandleFatalSignal(int sig, siginfo_t* info, void* context) {
  TRACE("Fatal signal %d", sig);

  // region digitalis - unconditional logcat dump of host signal frame so the
  // FB Katana / breakpad-style second-SEGV path produces a visible diagnostic
  // even when berberis.tracing is not enabled. The guest CPU dump (cpu.x[]
  // / cpu.insn_addr) lives in guest_signal_handling.cc since runtime_primitives
  // sits below guest_os_primitives in the link layering. Here we emit only
  // what is available from siginfo_t + ucontext_t (host signal frame).
#if defined(__ANDROID__)
  {
    auto* uc = static_cast<ucontext_t*>(context);
    unsigned long host_rip =
        uc ? static_cast<unsigned long>(uc->uc_mcontext.gregs[REG_RIP]) : 0;
    unsigned long host_rsp =
        uc ? static_cast<unsigned long>(uc->uc_mcontext.gregs[REG_RSP]) : 0;
    unsigned long host_rbp =
        uc ? static_cast<unsigned long>(uc->uc_mcontext.gregs[REG_RBP]) : 0;
    __android_log_print(
        ANDROID_LOG_ERROR, "berberis",
        "HandleFatalSignal: sig=%d si_addr=%p si_code=%d host_rip=0x%lx "
        "host_rsp=0x%lx host_rbp=0x%lx",
        sig, info ? info->si_addr : nullptr, info ? info->si_code : 0,
        host_rip, host_rsp, host_rbp);
    if (uc) {
      LogHostBacktrace(uc);
    }
  }
#endif
  // endregion

  OnCrash(sig, info, context);

  // Let the default crash reporter do the job. Restore the original signal action, as the default
  // crash reporter can re-raise the signal.
  sigaction(sig, &g_orig_action[sig], nullptr);
  if (g_orig_action[sig].sa_flags & SA_SIGINFO) {
    // Run the original signal action manually and provide actual siginfo and context.
    g_orig_action[sig].sa_sigaction(sig, info, context);
  } else {
    // This should be rare as debuggerd sets siginfo handlers for most signals. The original action
    // doesn't accept siginfo and context, so we re-raise the signal as accurate as possible and
    // hope for the best. If the signal is currently blocked we'll need to return from this handler
    // for the signal to be delivered.
    // TODO(b/232598137): Since the action doesn't accept siginfo it'll be ignored anyway, so
    // maybe we should just call g_orig_action[sig].sa_handler(sig) for immediate delivery.
    syscall(SYS_rt_tgsigqueueinfo, GetpidSyscall(), GettidSyscall(), sig, info);
  }
}

void InitCrashReporter() {
  struct sigaction action {};
  action.sa_sigaction = HandleFatalSignal;
  action.sa_flags = SA_SIGINFO | SA_ONSTACK;
  sigfillset(&action.sa_mask);

  sigaction(SIGSEGV, &action, &g_orig_action[SIGSEGV]);
  sigaction(SIGILL, &action, &g_orig_action[SIGILL]);
  sigaction(SIGFPE, &action, &g_orig_action[SIGFPE]);
  sigaction(SIGABRT, &action, &g_orig_action[SIGABRT]);
}

}  // namespace berberis
