// SPDX-License-Identifier: Apache-2.0
//
// Leptronator: consistency of the single guest CPU model. The instructions
// behind each advertised feature are checked in
// interpreter/arm64/interpreter_advertised_features_test.cc, and the
// guest-visible views (auxv, /proc/self/auxv, /proc/cpuinfo) in
// kernel_api/arm64/guest_cpu_views_test.cc.

#include "gtest/gtest.h"

#include <sstream>
#include <string>
#include <vector>

#include "berberis/guest_state/guest_cpu_features_arm64.h"

namespace berberis::arm64 {
namespace {

TEST(GuestCpuFeaturesArm64, AdvertisedFeatureString) {
  // Changing this list requires instruction-level tests for every added
  // feature (see guest_cpu_features_arm64.h).
  EXPECT_EQ(Arm64HwcapFeatureString(kGuestHwcap), "fp asimd aes pmull sha1 sha2 crc32 atomics cpuid");
  EXPECT_EQ(kGuestHwcap2, 0u);
}

TEST(GuestCpuFeaturesArm64, NotAdvertisedUntilImplemented) {
  // FP16 (fphp/asimdhp): half-precision across-lane reductions still decode
  // as Undefined (decoder/arm64_test/arm64_decoder_undefined_baseline.txt).
  EXPECT_EQ(kGuestHwcap & kHwcapFphp, 0u);
  EXPECT_EQ(kGuestHwcap & kHwcapAsimdhp, 0u);
  // Not yet verified instruction by instruction in every tier.
  EXPECT_EQ(kGuestHwcap & (kHwcapAsimdrdm | kHwcapLrcpc | kHwcapDcpop | kHwcapAsimddp |
                           kHwcapEvtstrm | kHwcapJscvt | kHwcapFcma | kHwcapSha3 | kHwcapSha512 |
                           kHwcapSve),
            0u);
}

TEST(GuestCpuFeaturesArm64, IdentityIsCortexA55AndConsistent) {
  EXPECT_EQ(kGuestMidr, 0x411FD050u);
  EXPECT_EQ((kGuestMidr >> 24) & 0xff, kGuestMidrImplementer);
  EXPECT_EQ((kGuestMidr >> 20) & 0xf, kGuestMidrVariant);
  EXPECT_EQ((kGuestMidr >> 4) & 0xfff, kGuestMidrPartNum);
  EXPECT_EQ(kGuestMidr & 0xf, kGuestMidrRevision);
  EXPECT_EQ(kGuestHwcap & ~kCortexA55Hwcap, 0u);
}

TEST(GuestCpuFeaturesArm64, IdRegistersDescribeTheModel) {
  EXPECT_NE(kGuestHwcap & kHwcapCpuid, 0u);
  EXPECT_EQ(kGuestIdAa64Isar0, 0x211120u);
  EXPECT_EQ(kGuestIdAa64Pfr0, 0x11u);
  // Each field follows its feature.
  EXPECT_EQ(IdAa64Isar0FromHwcap(0), 0u);
  EXPECT_EQ(IdAa64Isar0FromHwcap(kHwcapAes), 0x10u);
  EXPECT_EQ(IdAa64Isar0FromHwcap(kHwcapAes | kHwcapPmull), 0x20u);
  EXPECT_EQ(IdAa64Isar0FromHwcap(kHwcapSha1), 0x100u);
  EXPECT_EQ(IdAa64Isar0FromHwcap(kHwcapSha2), 0x1000u);
  EXPECT_EQ(IdAa64Isar0FromHwcap(kHwcapCrc32), 0x10000u);
  EXPECT_EQ(IdAa64Isar0FromHwcap(kHwcapAtomics), 0x200000u);
  EXPECT_EQ(IdAa64Pfr0FromHwcap(0), 0xff0011u);
}

std::vector<std::string> CpuinfoValues(const std::string& text, const std::string& key) {
  std::vector<std::string> values;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind(key, 0) == 0) {
      size_t colon = line.find(": ");
      values.push_back(colon == std::string::npos ? "" : line.substr(colon + 2));
    }
  }
  return values;
}

TEST(GuestCpuFeaturesArm64, CpuinfoDescribesTheModel) {
  const std::string text = FormatArm64Cpuinfo(3);
  auto processors = CpuinfoValues(text, "processor");
  ASSERT_EQ(processors.size(), 3u);
  EXPECT_EQ(processors[2], "2");
  for (const auto& v : CpuinfoValues(text, "Features")) {
    EXPECT_EQ(v, Arm64HwcapFeatureString(kGuestHwcap));
  }
  for (const auto& v : CpuinfoValues(text, "CPU implementer")) EXPECT_EQ(v, "0x41");
  for (const auto& v : CpuinfoValues(text, "CPU variant")) EXPECT_EQ(v, "0x1");
  for (const auto& v : CpuinfoValues(text, "CPU part")) EXPECT_EQ(v, "0xd05");
  for (const auto& v : CpuinfoValues(text, "CPU revision")) EXPECT_EQ(v, "0");
  for (const auto& v : CpuinfoValues(text, "CPU architecture")) EXPECT_EQ(v, "8");
  // BogoMIPS follows CNTFRQ_EL0 (2 * 19.2 MHz).
  for (const auto& v : CpuinfoValues(text, "BogoMIPS")) EXPECT_EQ(v, "38.40");
  EXPECT_EQ(CpuinfoValues(FormatArm64Cpuinfo(0), "processor").size(), 1u);
}

}  // namespace
}  // namespace berberis::arm64
