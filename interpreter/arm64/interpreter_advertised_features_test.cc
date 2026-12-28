// SPDX-License-Identifier: Apache-2.0
//
// Leptronator: every instruction covered by an advertised AT_HWCAP feature
// (guest_cpu_features_arm64.h) must be implemented. Each encoding below was
// produced by the toolchain assembler (clang-r510928, -march=armv8.1-a+crypto
// +crc, disassembled with llvm-objdump), covering every operation, operand
// size and memory order of FEAT_LSE and the crypto/CRC32 instructions. The
// test checks that the interpreter executes each one without raising SIGILL
// and advances the PC by one instruction; result values are covered by the
// golden tests in interpreter_only_families_test.cc and
// interpreter_memory_semantics_test.cc, and JIT tiers by the differential
// fuzzers and Arm64TierCoverage.
//
// FP and ASIMD (the base AdvSIMD set) are covered by the whole host suite.

#include "gtest/gtest.h"

#include <csetjmp>
#include <csignal>
#include <cstdint>
#include <cstring>

#include "berberis/guest_state/guest_addr.h"
#include "berberis/guest_state/guest_cpu_features_arm64.h"
#include "berberis/guest_state/guest_state.h"
#include "berberis/interpreter/arm64/interpreter.h"

namespace berberis {
namespace {

struct FeatureInsn {
  uint64_t hwcap;
  uint32_t encoding;
  const char* text;
};

constexpr FeatureInsn kAdvertisedFeatureInsns[] = {
    {arm64::kHwcapAes, 0x4e284820U, "aese v0.16b, v1.16b"},
    {arm64::kHwcapAes, 0x4e285820U, "aesd v0.16b, v1.16b"},
    {arm64::kHwcapAes, 0x4e286820U, "aesmc v0.16b, v1.16b"},
    {arm64::kHwcapAes, 0x4e287820U, "aesimc v0.16b, v1.16b"},
    {arm64::kHwcapPmull, 0x0e22e020U, "pmull v0.8h, v1.8b, v2.8b"},
    {arm64::kHwcapPmull, 0x4e22e020U, "pmull2 v0.8h, v1.16b, v2.16b"},
    {arm64::kHwcapPmull, 0x0ee2e020U, "pmull v0.1q, v1.1d, v2.1d"},
    {arm64::kHwcapPmull, 0x4ee2e020U, "pmull2 v0.1q, v1.2d, v2.2d"},
    {arm64::kHwcapSha1, 0x5e020020U, "sha1c q0, s1, v2.4s"},
    {arm64::kHwcapSha1, 0x5e021020U, "sha1p q0, s1, v2.4s"},
    {arm64::kHwcapSha1, 0x5e022020U, "sha1m q0, s1, v2.4s"},
    {arm64::kHwcapSha1, 0x5e280820U, "sha1h s0, s1"},
    {arm64::kHwcapSha1, 0x5e023020U, "sha1su0 v0.4s, v1.4s, v2.4s"},
    {arm64::kHwcapSha1, 0x5e281820U, "sha1su1 v0.4s, v1.4s"},
    {arm64::kHwcapSha2, 0x5e024020U, "sha256h q0, q1, v2.4s"},
    {arm64::kHwcapSha2, 0x5e025020U, "sha256h2 q0, q1, v2.4s"},
    {arm64::kHwcapSha2, 0x5e282820U, "sha256su0 v0.4s, v1.4s"},
    {arm64::kHwcapSha2, 0x5e026020U, "sha256su1 v0.4s, v1.4s, v2.4s"},
    {arm64::kHwcapCrc32, 0x1ac24020U, "crc32b w0, w1, w2"},
    {arm64::kHwcapCrc32, 0x1ac24420U, "crc32h w0, w1, w2"},
    {arm64::kHwcapCrc32, 0x1ac24820U, "crc32w w0, w1, w2"},
    {arm64::kHwcapCrc32, 0x9ac24c20U, "crc32x w0, w1, x2"},
    {arm64::kHwcapCrc32, 0x1ac25020U, "crc32cb w0, w1, w2"},
    {arm64::kHwcapCrc32, 0x1ac25420U, "crc32ch w0, w1, w2"},
    {arm64::kHwcapCrc32, 0x1ac25820U, "crc32cw w0, w1, w2"},
    {arm64::kHwcapCrc32, 0x9ac25c20U, "crc32cx w0, w1, x2"},
    {arm64::kHwcapAtomics, 0x38210062U, "ldaddb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78210062U, "ldaddh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8210062U, "ldadd w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8210062U, "ldadd x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a10062U, "ldaddab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a10062U, "ldaddah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a10062U, "ldadda w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a10062U, "ldadda x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38610062U, "ldaddlb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78610062U, "ldaddlh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8610062U, "ldaddl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8610062U, "ldaddl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e10062U, "ldaddalb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e10062U, "ldaddalh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e10062U, "ldaddal w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e10062U, "ldaddal x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38211062U, "ldclrb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78211062U, "ldclrh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8211062U, "ldclr w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8211062U, "ldclr x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a11062U, "ldclrab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a11062U, "ldclrah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a11062U, "ldclra w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a11062U, "ldclra x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38611062U, "ldclrlb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78611062U, "ldclrlh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8611062U, "ldclrl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8611062U, "ldclrl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e11062U, "ldclralb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e11062U, "ldclralh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e11062U, "ldclral w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e11062U, "ldclral x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38212062U, "ldeorb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78212062U, "ldeorh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8212062U, "ldeor w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8212062U, "ldeor x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a12062U, "ldeorab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a12062U, "ldeorah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a12062U, "ldeora w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a12062U, "ldeora x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38612062U, "ldeorlb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78612062U, "ldeorlh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8612062U, "ldeorl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8612062U, "ldeorl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e12062U, "ldeoralb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e12062U, "ldeoralh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e12062U, "ldeoral w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e12062U, "ldeoral x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38213062U, "ldsetb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78213062U, "ldseth w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8213062U, "ldset w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8213062U, "ldset x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a13062U, "ldsetab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a13062U, "ldsetah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a13062U, "ldseta w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a13062U, "ldseta x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38613062U, "ldsetlb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78613062U, "ldsetlh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8613062U, "ldsetl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8613062U, "ldsetl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e13062U, "ldsetalb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e13062U, "ldsetalh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e13062U, "ldsetal w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e13062U, "ldsetal x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38214062U, "ldsmaxb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78214062U, "ldsmaxh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8214062U, "ldsmax w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8214062U, "ldsmax x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a14062U, "ldsmaxab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a14062U, "ldsmaxah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a14062U, "ldsmaxa w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a14062U, "ldsmaxa x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38614062U, "ldsmaxlb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78614062U, "ldsmaxlh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8614062U, "ldsmaxl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8614062U, "ldsmaxl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e14062U, "ldsmaxalb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e14062U, "ldsmaxalh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e14062U, "ldsmaxal w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e14062U, "ldsmaxal x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38215062U, "ldsminb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78215062U, "ldsminh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8215062U, "ldsmin w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8215062U, "ldsmin x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a15062U, "ldsminab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a15062U, "ldsminah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a15062U, "ldsmina w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a15062U, "ldsmina x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38615062U, "ldsminlb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78615062U, "ldsminlh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8615062U, "ldsminl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8615062U, "ldsminl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e15062U, "ldsminalb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e15062U, "ldsminalh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e15062U, "ldsminal w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e15062U, "ldsminal x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38216062U, "ldumaxb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78216062U, "ldumaxh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8216062U, "ldumax w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8216062U, "ldumax x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a16062U, "ldumaxab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a16062U, "ldumaxah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a16062U, "ldumaxa w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a16062U, "ldumaxa x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38616062U, "ldumaxlb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78616062U, "ldumaxlh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8616062U, "ldumaxl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8616062U, "ldumaxl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e16062U, "ldumaxalb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e16062U, "ldumaxalh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e16062U, "ldumaxal w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e16062U, "ldumaxal x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38217062U, "lduminb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78217062U, "lduminh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8217062U, "ldumin w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8217062U, "ldumin x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a17062U, "lduminab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a17062U, "lduminah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a17062U, "ldumina w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a17062U, "ldumina x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38617062U, "lduminlb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78617062U, "lduminlh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8617062U, "lduminl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8617062U, "lduminl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e17062U, "lduminalb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e17062U, "lduminalh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e17062U, "lduminal w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e17062U, "lduminal x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38218062U, "swpb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78218062U, "swph w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8218062U, "swp w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8218062U, "swp x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38a18062U, "swpab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78a18062U, "swpah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8a18062U, "swpa w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8a18062U, "swpa x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38618062U, "swplb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78618062U, "swplh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8618062U, "swpl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8618062U, "swpl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x38e18062U, "swpalb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x78e18062U, "swpalh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xb8e18062U, "swpal w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xf8e18062U, "swpal x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x08a17c62U, "casb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x48a17c62U, "cash w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x88a17c62U, "cas w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xc8a17c62U, "cas x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x08247c66U, "casp w4, w5, w6, w7, [x3]"},
    {arm64::kHwcapAtomics, 0x48247c66U, "casp x4, x5, x6, x7, [x3]"},
    {arm64::kHwcapAtomics, 0x08e17c62U, "casab w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x48e17c62U, "casah w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x88e17c62U, "casa w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xc8e17c62U, "casa x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x08647c66U, "caspa w4, w5, w6, w7, [x3]"},
    {arm64::kHwcapAtomics, 0x48647c66U, "caspa x4, x5, x6, x7, [x3]"},
    {arm64::kHwcapAtomics, 0x08a1fc62U, "caslb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x48a1fc62U, "caslh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x88a1fc62U, "casl w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xc8a1fc62U, "casl x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x0824fc66U, "caspl w4, w5, w6, w7, [x3]"},
    {arm64::kHwcapAtomics, 0x4824fc66U, "caspl x4, x5, x6, x7, [x3]"},
    {arm64::kHwcapAtomics, 0x08e1fc62U, "casalb w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x48e1fc62U, "casalh w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0x88e1fc62U, "casal w1, w2, [x3]"},
    {arm64::kHwcapAtomics, 0xc8e1fc62U, "casal x1, x2, [x3]"},
    {arm64::kHwcapAtomics, 0x0864fc66U, "caspal w4, w5, w6, w7, [x3]"},
    {arm64::kHwcapAtomics, 0x4864fc66U, "caspal x4, x5, x6, x7, [x3]"},
    {arm64::kHwcapAtomics, 0x3821007fU, "staddb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7821007fU, "staddh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb821007fU, "stadd w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf821007fU, "stadd x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3861007fU, "staddlb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7861007fU, "staddlh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb861007fU, "staddl w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf861007fU, "staddl x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3821107fU, "stclrb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7821107fU, "stclrh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb821107fU, "stclr w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf821107fU, "stclr x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3861107fU, "stclrlb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7861107fU, "stclrlh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb861107fU, "stclrl w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf861107fU, "stclrl x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3821207fU, "steorb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7821207fU, "steorh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb821207fU, "steor w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf821207fU, "steor x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3861207fU, "steorlb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7861207fU, "steorlh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb861207fU, "steorl w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf861207fU, "steorl x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3821307fU, "stsetb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7821307fU, "stseth w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb821307fU, "stset w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf821307fU, "stset x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3861307fU, "stsetlb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7861307fU, "stsetlh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb861307fU, "stsetl w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf861307fU, "stsetl x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3821407fU, "stsmaxb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7821407fU, "stsmaxh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb821407fU, "stsmax w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf821407fU, "stsmax x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3861407fU, "stsmaxlb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7861407fU, "stsmaxlh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb861407fU, "stsmaxl w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf861407fU, "stsmaxl x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3821507fU, "stsminb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7821507fU, "stsminh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb821507fU, "stsmin w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf821507fU, "stsmin x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3861507fU, "stsminlb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7861507fU, "stsminlh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb861507fU, "stsminl w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf861507fU, "stsminl x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3821607fU, "stumaxb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7821607fU, "stumaxh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb821607fU, "stumax w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf821607fU, "stumax x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3861607fU, "stumaxlb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7861607fU, "stumaxlh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb861607fU, "stumaxl w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf861607fU, "stumaxl x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3821707fU, "stuminb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7821707fU, "stuminh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb821707fU, "stumin w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf821707fU, "stumin x1, [x3]"},
    {arm64::kHwcapAtomics, 0x3861707fU, "stuminlb w1, [x3]"},
    {arm64::kHwcapAtomics, 0x7861707fU, "stuminlh w1, [x3]"},
    {arm64::kHwcapAtomics, 0xb861707fU, "stuminl w1, [x3]"},
    {arm64::kHwcapAtomics, 0xf861707fU, "stuminl x1, [x3]"},
    {arm64::kHwcapCpuid, 0xd5380000U, "mrs x0, MIDR_EL1"},
    {arm64::kHwcapCpuid, 0xd53800a0U, "mrs x0, MPIDR_EL1"},
    {arm64::kHwcapCpuid, 0xd53800c0U, "mrs x0, REVIDR_EL1"},
    {arm64::kHwcapCpuid, 0xd5380400U, "mrs x0, ID_AA64PFR0_EL1"},
    {arm64::kHwcapCpuid, 0xd5380420U, "mrs x0, ID_AA64PFR1_EL1"},
    {arm64::kHwcapCpuid, 0xd5380500U, "mrs x0, ID_AA64DFR0_EL1"},
    {arm64::kHwcapCpuid, 0xd5380600U, "mrs x0, ID_AA64ISAR0_EL1"},
    {arm64::kHwcapCpuid, 0xd5380620U, "mrs x0, ID_AA64ISAR1_EL1"},
    {arm64::kHwcapCpuid, 0xd5380700U, "mrs x0, ID_AA64MMFR0_EL1"},
};

sigjmp_buf g_sigill_jmp;

void OnSigill(int) {
  siglongjmp(g_sigill_jmp, 1);
}

// Interprets one instruction; false if it raised SIGILL (Undefined).
bool InterpretWithoutSigill(ThreadState* state) {
  struct sigaction action {};
  struct sigaction old_action {};
  action.sa_handler = OnSigill;
  sigemptyset(&action.sa_mask);
  sigaction(SIGILL, &action, &old_action);
  bool ok = false;
  if (sigsetjmp(g_sigill_jmp, 1) == 0) {
    InterpretInsn(state);
    ok = true;
  }
  sigaction(SIGILL, &old_action, nullptr);
  return ok;
}

TEST(Arm64AdvertisedFeatures, EveryAdvertisedFeatureIsCovered) {
  uint64_t covered = arm64::kHwcapFp | arm64::kHwcapAsimd;  // whole-suite coverage
  for (const auto& insn : kAdvertisedFeatureInsns) {
    covered |= insn.hwcap;
  }
  // A feature added to kGuestHwcap needs instruction rows here first.
  EXPECT_EQ(arm64::kGuestHwcap & ~covered, 0u);
}

TEST(Arm64AdvertisedFeatures, InterpreterImplementsEveryInstruction) {
  alignas(16) uint64_t memory[8] = {};
  for (const auto& insn : kAdvertisedFeatureInsns) {
    if ((arm64::kGuestHwcap & insn.hwcap) == 0) {
      continue;
    }
    SCOPED_TRACE(insn.text);
    ThreadState state{};
    memset(memory, 0x5a, sizeof(memory));
    // Operands: data registers get arbitrary values; x3 is the address operand.
    for (int r = 0; r < 8; ++r) {
      state.cpu.x[r] = 0x0102030405060708ULL * (r + 1);
    }
    state.cpu.x[3] = ToGuestAddr(memory);
    uint32_t code = insn.encoding;
    state.cpu.insn_addr = ToGuestAddr(&code);
    EXPECT_TRUE(InterpretWithoutSigill(&state)) << "raised SIGILL";
    EXPECT_EQ(state.cpu.insn_addr, ToGuestAddr(&code) + 4);
  }
}

}  // namespace
}  // namespace berberis
