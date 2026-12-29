// SPDX-License-Identifier: Apache-2.0
//
// Leptronator: the single description of the ARM64 CPU that guest code is
// told it runs on. Every guest-visible view is derived from it:
//
//   - AT_HWCAP / AT_HWCAP2 in the guest auxiliary vector (getauxval and the
//     synthesised /proc/self/auxv): guest_loader/arm64/guest_loader_arch.cc
//   - the synthesised guest /proc/cpuinfo: kernel_api/arm64/open_emulation.cc
//   - the static /system/etc/cpuinfo.arm64.txt that libnativebridge
//     bind-mounts over /proc/cpuinfo for the app process (generated at build
//     time from FormatArm64Cpuinfo below)
//   - MRS of MIDR_EL1, CTR_EL0, DCZID_EL0 and CNTFRQ_EL0 in the interpreter
//     and the lite JIT
//   - MRS of the ID_AA64*_EL1 registers in the interpreter (no JIT tier lowers
//     them), as Linux emulates it for user space
//
// Rules:
//   - Advertise a feature only when every instruction it covers is decoded,
//     interpreted and JIT-translated correctly, with regression tests
//     (guest_state/arm64/guest_cpu_features_arm64_test.cc and the
//     interpreter's advertised-feature tests).
//   - The advertised set must be a subset of what the named CPU (MIDR)
//     really implements, so the identity stays internally consistent.
//   - The ID registers show exactly the features in kGuestHwcap. A feature
//     added there needs its ID register field below (checked at compile time).

#ifndef BERBERIS_GUEST_STATE_GUEST_CPU_FEATURES_ARM64_H_
#define BERBERIS_GUEST_STATE_GUEST_CPU_FEATURES_ARM64_H_

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace berberis::arm64 {

// Linux uapi arch/arm64/include/uapi/asm/hwcap.h, AT_HWCAP bits 0-31.
inline constexpr uint64_t kHwcapFp = 1ULL << 0;
inline constexpr uint64_t kHwcapAsimd = 1ULL << 1;
inline constexpr uint64_t kHwcapEvtstrm = 1ULL << 2;
inline constexpr uint64_t kHwcapAes = 1ULL << 3;
inline constexpr uint64_t kHwcapPmull = 1ULL << 4;
inline constexpr uint64_t kHwcapSha1 = 1ULL << 5;
inline constexpr uint64_t kHwcapSha2 = 1ULL << 6;
inline constexpr uint64_t kHwcapCrc32 = 1ULL << 7;
inline constexpr uint64_t kHwcapAtomics = 1ULL << 8;
inline constexpr uint64_t kHwcapFphp = 1ULL << 9;
inline constexpr uint64_t kHwcapAsimdhp = 1ULL << 10;
inline constexpr uint64_t kHwcapCpuid = 1ULL << 11;
inline constexpr uint64_t kHwcapAsimdrdm = 1ULL << 12;
inline constexpr uint64_t kHwcapJscvt = 1ULL << 13;
inline constexpr uint64_t kHwcapFcma = 1ULL << 14;
inline constexpr uint64_t kHwcapLrcpc = 1ULL << 15;
inline constexpr uint64_t kHwcapDcpop = 1ULL << 16;
inline constexpr uint64_t kHwcapSha3 = 1ULL << 17;
inline constexpr uint64_t kHwcapSm3 = 1ULL << 18;
inline constexpr uint64_t kHwcapSm4 = 1ULL << 19;
inline constexpr uint64_t kHwcapAsimddp = 1ULL << 20;
inline constexpr uint64_t kHwcapSha512 = 1ULL << 21;
inline constexpr uint64_t kHwcapSve = 1ULL << 22;
inline constexpr uint64_t kHwcapAsimdfhm = 1ULL << 23;
inline constexpr uint64_t kHwcapDit = 1ULL << 24;
inline constexpr uint64_t kHwcapUscat = 1ULL << 25;
inline constexpr uint64_t kHwcapIlrcpc = 1ULL << 26;
inline constexpr uint64_t kHwcapFlagm = 1ULL << 27;
inline constexpr uint64_t kHwcapSsbs = 1ULL << 28;
inline constexpr uint64_t kHwcapSb = 1ULL << 29;
inline constexpr uint64_t kHwcapPaca = 1ULL << 30;
inline constexpr uint64_t kHwcapPacg = 1ULL << 31;

// /proc/cpuinfo "Features" names for AT_HWCAP bits 0-31, in the kernel's
// order (arch/arm64/kernel/cpuinfo.c, hwcap_str[]).
inline constexpr const char* kHwcapNames[32] = {
    "fp",     "asimd",   "evtstrm", "aes",     "pmull",   "sha1",  "sha2",   "crc32",
    "atomics", "fphp",   "asimdhp", "cpuid",   "asimdrdm", "jscvt", "fcma",   "lrcpc",
    "dcpop",  "sha3",    "sm3",     "sm4",     "asimddp", "sha512", "sve",    "asimdfhm",
    "dit",    "uscat",   "ilrcpc",  "flagm",   "ssbs",    "sb",    "paca",   "pacg",
};

// AT_HWCAP2 auxiliary vector type (26 on every Linux architecture). Defined
// here because older host sysroots (glibc 2.17) predate it.
inline constexpr uint64_t kAtHwcap2 = 26;

// What the guest is told. Conservative: only features whose whole
// instruction set is implemented and tested in every tier.
inline constexpr uint64_t kGuestHwcap = kHwcapFp | kHwcapAsimd | kHwcapAes | kHwcapPmull |
                                        kHwcapSha1 | kHwcapSha2 | kHwcapCrc32 | kHwcapAtomics |
                                        kHwcapCpuid;
inline constexpr uint64_t kGuestHwcap2 = 0;

// Identity: Arm Cortex-A55 r1p0 (ARMv8.2-A). Its real feature set (below) is
// a superset of kGuestHwcap, so the identity is consistent with every
// advertised feature (an ARMv8.0 core such as Cortex-A53 has no LSE atomics).
inline constexpr uint64_t kGuestMidrImplementer = 0x41;  // Arm Ltd
inline constexpr uint64_t kGuestMidrVariant = 0x1;
inline constexpr uint64_t kGuestMidrArchitecture = 0xf;  // features given by ID registers
inline constexpr uint64_t kGuestMidrPartNum = 0xd05;     // Cortex-A55
inline constexpr uint64_t kGuestMidrRevision = 0x0;
inline constexpr uint64_t kGuestMidr = (kGuestMidrImplementer << 24) | (kGuestMidrVariant << 20) |
                                       (kGuestMidrArchitecture << 16) | (kGuestMidrPartNum << 4) |
                                       kGuestMidrRevision;
static_assert(kGuestMidr == 0x411FD050ULL);

// AT_HWCAP features a real Cortex-A55 reports under Linux.
inline constexpr uint64_t kCortexA55Hwcap =
    kHwcapFp | kHwcapAsimd | kHwcapEvtstrm | kHwcapAes | kHwcapPmull | kHwcapSha1 | kHwcapSha2 |
    kHwcapCrc32 | kHwcapAtomics | kHwcapFphp | kHwcapAsimdhp | kHwcapCpuid | kHwcapAsimdrdm |
    kHwcapLrcpc | kHwcapDcpop | kHwcapAsimddp;
static_assert((kGuestHwcap & ~kCortexA55Hwcap) == 0,
              "advertised features must be a subset of the identified CPU's features");

// ID registers as Linux shows them to user space (Documentation/arch/arm64/
// cpu-feature-registers.rst), derived from a HWCAP mask.
// ID_AA64ISAR0_EL1: AES [7:4] (2 = with PMULL), SHA1 [11:8], SHA2 [15:12],
// CRC32 [19:16], Atomic [23:20] (2 = LSE).
constexpr uint64_t IdAa64Isar0FromHwcap(uint64_t hwcap) {
  uint64_t value = 0;
  if (hwcap & kHwcapPmull) {
    value |= 2ULL << 4;
  } else if (hwcap & kHwcapAes) {
    value |= 1ULL << 4;
  }
  if (hwcap & kHwcapSha1) value |= 1ULL << 8;
  if (hwcap & kHwcapSha2) value |= 1ULL << 12;
  if (hwcap & kHwcapCrc32) value |= 1ULL << 16;
  if (hwcap & kHwcapAtomics) value |= 2ULL << 20;
  return value;
}
// ID_AA64PFR0_EL1: EL0 [3:0] and EL1 [7:4] AArch64 only; FP [19:16] and
// AdvSIMD [23:20] read 0 (implemented, no FP16) or 0xf (not implemented).
constexpr uint64_t IdAa64Pfr0FromHwcap(uint64_t hwcap) {
  uint64_t value = 0x11;
  if (!(hwcap & kHwcapFp)) value |= 0xfULL << 16;
  if (!(hwcap & kHwcapAsimd)) value |= 0xfULL << 20;
  return value;
}
inline constexpr uint64_t kGuestIdAa64Isar0 = IdAa64Isar0FromHwcap(kGuestHwcap);
inline constexpr uint64_t kGuestIdAa64Pfr0 = IdAa64Pfr0FromHwcap(kGuestHwcap);
inline constexpr uint64_t kGuestMpidr = 1ULL << 31;  // what Linux returns to user space
inline constexpr uint64_t kGuestRevidr = 0;
static_assert((kGuestHwcap & ~(kHwcapFp | kHwcapAsimd | kHwcapAes | kHwcapPmull | kHwcapSha1 |
                               kHwcapSha2 | kHwcapCrc32 | kHwcapAtomics | kHwcapCpuid)) == 0 &&
                  kGuestHwcap2 == 0,
              "add the ID register fields of newly advertised features");

// Other guest-visible system registers (values unchanged from Digitalis).
// CTR_EL0: IminLine=4, DminLine=4 (64-byte lines), L1Ip=PIPT, ERG=4, CWG=4.
inline constexpr uint64_t kGuestCtrEl0 = 0x8444c004ULL;
// DCZID_EL0: DZP=1, DC ZVA prohibited (the translator does not implement it).
inline constexpr uint64_t kGuestDczidEl0 = 0x10ULL;
// CNTFRQ_EL0: 19.2 MHz, the usual Android generic-timer rate; CNTVCT/CNTPCT
// are scaled to it.
inline constexpr uint64_t kGuestCntfrqEl0 = 19200000ULL;

// The "Features" value for a HWCAP mask, in kernel order, space-separated.
inline std::string Arm64HwcapFeatureString(uint64_t hwcap) {
  std::string out;
  for (size_t bit = 0; bit < 32; ++bit) {
    if (hwcap & (1ULL << bit)) {
      if (!out.empty()) out += ' ';
      out += kHwcapNames[bit];
    }
  }
  return out;
}

// /proc/cpuinfo text for `num_cpus` CPUs, in the arm64 kernel layout
// (arch/arm64/kernel/cpuinfo.c c_show), describing kGuestMidr/kGuestHwcap.
inline std::string FormatArm64Cpuinfo(int num_cpus) {
  if (num_cpus < 1) num_cpus = 1;
  const std::string features = Arm64HwcapFeatureString(kGuestHwcap);
  std::string out;
  for (int i = 0; i < num_cpus; ++i) {
    char block[512];
    int n = snprintf(block,
                     sizeof(block),
                     "processor\t: %d\n"
                     "BogoMIPS\t: %.2f\n"
                     "Features\t: %s\n"
                     "CPU implementer\t: 0x%02x\n"
                     "CPU architecture: 8\n"
                     "CPU variant\t: 0x%x\n"
                     "CPU part\t: 0x%03x\n"
                     "CPU revision\t: %u\n"
                     "\n",
                     i,
                     // BogoMIPS = 2 * CNTFRQ / 1e6 on arm64.
                     2.0 * static_cast<double>(kGuestCntfrqEl0) / 1e6,
                     features.c_str(),
                     static_cast<unsigned>(kGuestMidrImplementer),
                     static_cast<unsigned>(kGuestMidrVariant),
                     static_cast<unsigned>(kGuestMidrPartNum),
                     static_cast<unsigned>(kGuestMidrRevision));
    if (n > 0 && static_cast<size_t>(n) < sizeof(block)) out.append(block, static_cast<size_t>(n));
  }
  return out;
}

}  // namespace berberis::arm64

#endif  // BERBERIS_GUEST_STATE_GUEST_CPU_FEATURES_ARM64_H_
