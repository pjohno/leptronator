// SPDX-License-Identifier: Apache-2.0
//
// Leptronator: Arm's FRECPE and FRSQRTE estimates for the JIT tiers.
//
// x86 has no instruction that gives Arm's 8-bit estimates, but they are a
// function of few bits. Let h be the high 32 bits of a double, or a whole
// single; E its exponent field and F the top 8 bits of its fraction. Arm ARM
// FPRecipEstimate and FPRSqrtEstimate give, for a normal operand with a normal
// result:
//
//   FRECPE:  sign:(253 - E):r(F):0        = table[F] - sign:E:0
//   FRSQRTE: 0:((380 - E) >> 1):s(E<0>,F):0 = table[E<0>:F] - (E >> 1):0
//
// (2045 and 3068 for doubles, whose low 32 result bits are zero.) A lookup, a
// subtraction and a range check are exact, need no FP instruction (so FPSR
// stays untouched, as on Arm) and do not depend on the host CPU. The operands
// outside the range (zero, subnormal, infinite, NaN, FRSQRTE of a negative
// number and FRECPE results that are not normal) set FPSR flags or need more
// steps: the JIT tiers leave them to Interpreter::FpEstimate.

#ifndef BERBERIS_GUEST_STATE_FP_ESTIMATE_ARM64_H_
#define BERBERIS_GUEST_STATE_FP_ESTIMATE_ARM64_H_

#include <array>
#include <cstdint>

namespace berberis::arm64 {

struct FpEstimate {
  // Indexed by the bits of h left by (h << index_shl) >> index_shr.
  std::array<uint32_t, 512> table;
  int8_t index_shl;
  int8_t index_shr;
  // The subtrahend is (x >> exponent_shr) << exponent_shl, on whole lanes.
  int8_t exponent_shr;
  int8_t exponent_shl;
  // FRECPE takes the magnitude of h first. The operand is in range when
  // int32(h + range_bias) <= int32(range_max).
  uint32_t range_bias;
  uint32_t range_max;
};

constexpr FpEstimate MakeFpEstimate(bool is_rsqrt, bool is_double) {
  const int fraction_bits = is_double ? 20 : 23;  // of h
  const uint32_t max_exponent = is_double ? 0x7ff : 0xff;
  FpEstimate e{};
  for (uint32_t i = 0; i < (is_rsqrt ? 512u : 256u); ++i) {
    uint32_t estimate;
    uint32_t exponent;
    if (is_rsqrt) {
      // RecipSqrtEstimate, on 0.25 <= operand < 1: an even E keeps all of F.
      const bool odd = i & 0x100;
      uint32_t a = odd ? (0x80 | (i & 0xff) >> 1) : (0x100 | (i & 0xff));
      a = a < 256 ? a * 2 + 1 : (((a >> 1) << 1) + 1) * 2;
      uint32_t b = 512;
      while (uint64_t{a} * (b + 1) * (b + 1) < (1u << 28)) ++b;
      estimate = (b + 1) / 2;
      exponent = (is_double ? 1534 : 190) - (odd ? 1 : 0);
    } else {
      // RecipEstimate.
      estimate = ((1u << 19) / ((0x100 | i) * 2 + 1) + 1) / 2;
      exponent = is_double ? 2045 : 253;
    }
    e.table[i] = exponent << fraction_bits | (estimate & 0xff) << (fraction_bits - 8);
  }
  const int index_bits = is_rsqrt ? 9 : 8;
  e.index_shl = static_cast<int8_t>(32 - (fraction_bits - 8) - index_bits);
  e.index_shr = static_cast<int8_t>(32 - index_bits);
  e.exponent_shl = is_double ? 52 : 23;
  e.exponent_shr = static_cast<int8_t>(e.exponent_shl + (is_rsqrt ? 1 : 0));
  const uint32_t lowest = 1u << fraction_bits;
  const uint32_t highest = (max_exponent - (is_rsqrt ? 0 : 2)) * lowest - 1;
  e.range_bias = 0x80000000u - lowest;
  e.range_max = highest - lowest - 0x80000000u;
  return e;
}

// [is_rsqrt][is_double]
inline constexpr FpEstimate kFpEstimates[2][2] = {
    {MakeFpEstimate(false, false), MakeFpEstimate(false, true)},
    {MakeFpEstimate(true, false), MakeFpEstimate(true, true)},
};

}  // namespace berberis::arm64

#endif  // BERBERIS_GUEST_STATE_FP_ESTIMATE_ARM64_H_
