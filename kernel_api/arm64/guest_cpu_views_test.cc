// SPDX-License-Identifier: Apache-2.0
//
// Leptronator: the guest-visible CPU views agree with the guest CPU model
// (guest_cpu_features_arm64.h) across the guest's procfs access paths:
// openat with absolute, dirfd-relative and /proc/thread-self paths, openat2
// (including O_* flag translation), fstat on the synthesised descriptors, and
// procfs read-only semantics.

#include "gtest/gtest.h"

#include <elf.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "berberis/guest_os_primitives/guest_thread.h"
#include "berberis/guest_state/guest_cpu_features_arm64.h"
#include "berberis/guest_state/guest_state.h"
#include "berberis/kernel_api/guest_auxv.h"
#include "berberis/kernel_api/open_emulation.h"
#include "berberis/kernel_api/run_guest_syscall.h"

namespace berberis {
namespace {

// arm64 (asm-generic) syscall numbers.
constexpr long kNrOpenat = 56;
constexpr long kNrClose = 57;
constexpr long kNrRead = 63;
constexpr long kNrFstat = 80;
constexpr long kNrOpenat2 = 437;
// arm64 guest O_* values that differ from x86_64.
constexpr uint64_t kGuestONofollow = 0x8000;    // x86_64: 0x20000
constexpr uint64_t kGuestODirectory = 0x4000;   // x86_64: 0x10000

// Runs guest syscalls on a guest thread created for the test.
class GuestSyscalls {
 public:
  GuestSyscalls() : thread_(GuestThread::CreateForTest(&state_)) { state_.thread = thread_; }

  long Call(long nr, uint64_t a0 = 0, uint64_t a1 = 0, uint64_t a2 = 0, uint64_t a3 = 0) {
    state_.cpu.x[0] = a0;
    state_.cpu.x[1] = a1;
    state_.cpu.x[2] = a2;
    state_.cpu.x[3] = a3;
    state_.cpu.x[4] = 0;
    state_.cpu.x[5] = 0;
    state_.cpu.x[8] = static_cast<uint64_t>(nr);
    RunGuestSyscall(&state_);
    return static_cast<long>(state_.cpu.x[0]);  // -errno on failure
  }

  bool ok() const { return thread_ != nullptr; }

  std::string ReadAll(long fd) {
    std::string out;
    char buf[512];
    for (;;) {
      long n = Call(kNrRead, fd, reinterpret_cast<uint64_t>(buf), sizeof(buf));
      if (n <= 0) break;
      out.append(buf, static_cast<size_t>(n));
    }
    return out;
  }

 private:
  ThreadState state_{};
  GuestThread* thread_;
};

const uint64_t kTestAuxv[] = {
    AT_HWCAP, arm64::kGuestHwcap, arm64::kAtHwcap2, arm64::kGuestHwcap2, AT_PAGESZ, 4096, AT_NULL,
    // no value word: the loader's layout; the served view completes the pair
};

std::string ExpectedAuxvBytes() {
  const uint64_t words[] = {AT_HWCAP, arm64::kGuestHwcap, arm64::kAtHwcap2, arm64::kGuestHwcap2,
                            AT_PAGESZ, 4096, AT_NULL, 0};
  return std::string(reinterpret_cast<const char*>(words), sizeof(words));
}

void RunOnGuestThread(void (*body)(GuestSyscalls&)) {
  std::thread worker([body] {
    GuestSyscalls g;
    ASSERT_TRUE(g.ok());
    body(g);
  });
  worker.join();
}

TEST(GuestCpuViews, ProcSelfAuxvServesTheGuestVector) {
  SetGuestAuxv(kTestAuxv, sizeof(kTestAuxv) / sizeof(kTestAuxv[0]));
  RunOnGuestThread([](GuestSyscalls& g) {
    for (const char* path : {"/proc/self/auxv", "/proc/thread-self/auxv"}) {
      SCOPED_TRACE(path);
      long fd = g.Call(kNrOpenat, static_cast<uint64_t>(AT_FDCWD), reinterpret_cast<uint64_t>(path),
                       O_RDONLY);
      ASSERT_GE(fd, 0);
      EXPECT_EQ(g.ReadAll(fd), ExpectedAuxvBytes());
      // The guest gets the arm64 struct stat layout: st_dev, st_ino (u64 at
      // offset 8), st_mode (u32 at offset 16), ... (128 bytes).
      alignas(8) uint8_t guest_stat[128] = {};
      EXPECT_EQ(g.Call(kNrFstat, fd, reinterpret_cast<uint64_t>(guest_stat)), 0);
      uint64_t guest_ino;
      uint32_t guest_mode;
      memcpy(&guest_ino, guest_stat + 8, sizeof(guest_ino));
      memcpy(&guest_mode, guest_stat + 16, sizeof(guest_mode));
      struct stat proc_st;
      ASSERT_EQ(stat("/proc/self/auxv", &proc_st), 0);
      EXPECT_EQ(guest_mode, proc_st.st_mode);  // procfs view, not a memfd
      EXPECT_EQ(guest_ino, proc_st.st_ino);
      EXPECT_EQ(g.Call(kNrClose, fd), 0);
    }
    // dirfd-relative, as e.g. a library walking /proc/self would open it.
    int dir = open("/proc/self", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    ASSERT_GE(dir, 0);
    long fd = g.Call(kNrOpenat, static_cast<uint64_t>(dir), reinterpret_cast<uint64_t>("auxv"),
                     O_RDONLY);
    ASSERT_GE(fd, 0);
    EXPECT_EQ(g.ReadAll(fd), ExpectedAuxvBytes());
    g.Call(kNrClose, fd);
    close(dir);
    // Read-only, like procfs.
    EXPECT_EQ(g.Call(kNrOpenat, static_cast<uint64_t>(AT_FDCWD),
                     reinterpret_cast<uint64_t>("/proc/self/auxv"), O_RDWR),
              -EACCES);
  });
}

TEST(GuestCpuViews, ProcSelfAuxvHonoursCloexec) {
  SetGuestAuxv(kTestAuxv, sizeof(kTestAuxv) / sizeof(kTestAuxv[0]));
  RunOnGuestThread([](GuestSyscalls& g) {
    long fd = g.Call(kNrOpenat, static_cast<uint64_t>(AT_FDCWD),
                     reinterpret_cast<uint64_t>("/proc/self/auxv"), O_RDONLY);
    ASSERT_GE(fd, 0);
    EXPECT_EQ(fcntl(static_cast<int>(fd), F_GETFD) & FD_CLOEXEC, 0);
    g.Call(kNrClose, fd);
    fd = g.Call(kNrOpenat, static_cast<uint64_t>(AT_FDCWD),
                reinterpret_cast<uint64_t>("/proc/self/auxv"), O_RDONLY | O_CLOEXEC);
    ASSERT_GE(fd, 0);
    EXPECT_NE(fcntl(static_cast<int>(fd), F_GETFD) & FD_CLOEXEC, 0);
    g.Call(kNrClose, fd);
  });
}

TEST(GuestCpuViews, Openat2UsesTheSameViewsAndTranslatesFlags) {
  SetGuestAuxv(kTestAuxv, sizeof(kTestAuxv) / sizeof(kTestAuxv[0]));
  RunOnGuestThread([](GuestSyscalls& g) {
    uint64_t how[3] = {O_RDONLY, 0, 0};  // struct open_how {flags, mode, resolve}
    long fd = g.Call(kNrOpenat2, static_cast<uint64_t>(AT_FDCWD),
                     reinterpret_cast<uint64_t>("/proc/self/auxv"), reinterpret_cast<uint64_t>(how),
                     sizeof(how));
    ASSERT_GE(fd, 0);
    EXPECT_EQ(g.ReadAll(fd), ExpectedAuxvBytes());
    g.Call(kNrClose, fd);
    // Guest O_NOFOLLOW on a symlink must fail with ELOOP. Untranslated, the
    // arm64 bit would be x86_64 O_LARGEFILE and the open would succeed.
    uint64_t nofollow[3] = {O_RDONLY | kGuestONofollow, 0, 0};
    EXPECT_EQ(g.Call(kNrOpenat2, static_cast<uint64_t>(AT_FDCWD),
                     reinterpret_cast<uint64_t>("/proc/self"), reinterpret_cast<uint64_t>(nofollow),
                     sizeof(nofollow)),
              -ELOOP);
    // Guest O_DIRECTORY on a regular file must fail with ENOTDIR.
    uint64_t directory[3] = {O_RDONLY | kGuestODirectory, 0, 0};
    EXPECT_EQ(g.Call(kNrOpenat2, static_cast<uint64_t>(AT_FDCWD),
                     reinterpret_cast<uint64_t>("/proc/self/status"),
                     reinterpret_cast<uint64_t>(directory), sizeof(directory)),
              -ENOTDIR);
  });
}

TEST(GuestCpuViews, ProcCpuinfoDescribesTheModel) {
  RunOnGuestThread([](GuestSyscalls& g) {
    long fd = g.Call(kNrOpenat, static_cast<uint64_t>(AT_FDCWD),
                     reinterpret_cast<uint64_t>("/proc/cpuinfo"), O_RDONLY);
    ASSERT_GE(fd, 0);
    std::string text = g.ReadAll(fd);
    g.Call(kNrClose, fd);
    long online = sysconf(_SC_NPROCESSORS_ONLN);
    EXPECT_EQ(text, arm64::FormatArm64Cpuinfo(static_cast<int>(online)));
    EXPECT_EQ(text.find("GenuineIntel"), std::string::npos);
    EXPECT_EQ(text.find("AuthenticAMD"), std::string::npos);
    EXPECT_EQ(g.Call(kNrOpenat, static_cast<uint64_t>(AT_FDCWD),
                     reinterpret_cast<uint64_t>("/proc/cpuinfo"), O_WRONLY),
              -EACCES);
  });
}

}  // namespace
}  // namespace berberis
