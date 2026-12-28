// Copyright (C) 2026 The Android Open Source Project
// SPDX-License-Identifier: Apache-2.0

#ifndef BERBERIS_TEST_UTILS_ARM64_FP_ROUNDING_H_
#define BERBERIS_TEST_UTILS_ARM64_FP_ROUNDING_H_

#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <vector>
#include <xmmintrin.h>

#include "gtest/gtest.h"
#include "berberis/guest_state/guest_state.h"
#include "berberis/interpreter/arm64/interpreter.h"

namespace berberis::fp_rounding_test {

// Set rounding through a decoded guest MSR, exercising the FPCR -> MXCSR map.
// Restore the full host environment even after an ASSERT aborts a test helper.
class ScopedFpcr {
 public:
  explicit ScopedFpcr(ThreadState& state) : state_(state), saved_(_mm_getcsr()) {}
  ~ScopedFpcr() { _mm_setcsr(saved_); }
  void Set(unsigned mode) {
    const uint32_t msr_fpcr_x0 = 0xd51b4400;
    state_.cpu.x[0] = uint64_t{mode} << 22;
    state_.cpu.insn_addr = ToGuestAddr(&msr_fpcr_x0);
    InterpretInsn(&state_);
    EXPECT_EQ(state_.cpu.cached_fpcr, mode << 22);
  }
 private:
  ThreadState& state_;
  unsigned saved_;
};

template <typename T>
void SetLanes(ThreadState& state, unsigned reg, T value) {
  for (unsigned offset = 0; offset < 16; offset += sizeof(T)) {
    memcpy(reinterpret_cast<char*>(&state.cpu.v[reg]) + offset, &value, sizeof(T));
  }
}

template <typename T>
void ExpectLanes(ThreadState& state, T value, unsigned lanes) {
  // Compare bits, including signed zero. Also check scalar and .4H upper clearing.
  __uint128_t expected = 0;
  for (unsigned lane = 0; lane < lanes; ++lane) {
    memcpy(reinterpret_cast<char*>(&expected) + lane * sizeof(T), &value, sizeof(T));
  }
  EXPECT_EQ(static_cast<uint64_t>(state.cpu.v[0]), static_cast<uint64_t>(expected));
  EXPECT_EQ(static_cast<uint64_t>(state.cpu.v[0] >> 64), static_cast<uint64_t>(expected >> 64));
}

// Literal expected binary16 encodings, in ARM RMode order: nearest, up, down,
// zero. They are independent of both the interpreter helper and host F16C.
template <typename Run>
void HalfConversions(ThreadState& state, Run run) {
  ScopedFpcr fpcr(state);
  struct Case { double input; uint16_t expected[4]; bool double_only = false; };
  const Case cases[] = {
      {0.0, {0, 0, 0, 0}},
      {1.0, {0x3c00, 0x3c00, 0x3c00, 0x3c00}},
      {0x1.003p0, {0x3c01, 0x3c01, 0x3c00, 0x3c00}},
      {0x1.002p0, {0x3c00, 0x3c01, 0x3c00, 0x3c00}},
      {0x1.006p0, {0x3c02, 0x3c02, 0x3c01, 0x3c01}},
      {0x1p-24, {1, 1, 1, 1}},
      {0x1p-25, {0, 1, 0, 0}},
      {0x1.001p-25, {1, 1, 0, 0}},
      {0x1.ffcp-15, {0x400, 0x400, 0x3ff, 0x3ff}},
      {65504.0, {0x7bff, 0x7bff, 0x7bff, 0x7bff}},
      {65520.0, {0x7c00, 0x7c00, 0x7bff, 0x7bff}},
      {0x1p32, {0x7c00, 0x7c00, 0x7bff, 0x7bff}},
      {0x1p-149, {0, 1, 0, 0}},
      {std::numeric_limits<double>::infinity(), {0x7c00, 0x7c00, 0x7c00, 0x7c00}},
      {std::numeric_limits<double>::quiet_NaN(), {0x7e00, 0x7e00, 0x7e00, 0x7e00}},
      // Adjacent FP64 values around FP16 midpoints collapse to an FP32 tie.
      {0x1.0020000000001p0, {0x3c01, 0x3c01, 0x3c00, 0x3c00}, true},
      {0x1.005ffffffffffp0, {0x3c01, 0x3c02, 0x3c01, 0x3c01}, true},
      {0x1p-1074, {0, 1, 0, 0}, true},
  };
  for (unsigned mode = 0; mode < 4; ++mode) {
    for (bool negative : {false, true}) {
      for (const auto& c : cases) {
        unsigned magnitude_mode = negative && (mode == 1 || mode == 2) ? 3 - mode : mode;
        uint16_t expected = c.expected[magnitude_mode] | (negative ? 0x8000 : 0);
        double value = negative ? -c.input : c.input;
        for (bool is_double : {false, true}) {
          if (c.double_only && !is_double) continue;
          SCOPED_TRACE(::testing::Message() << "mode=" << mode << " input=" << value
                                           << " double=" << is_double);
          fpcr.Set(mode);
          state.cpu.v[0] = ~__uint128_t{0};
          if (is_double) SetLanes(state, 1, value);
          else SetLanes(state, 1, static_cast<float>(value));
          // FCVT H0,S1 / FCVT H0,D1. The second must use interpreter fallback.
          ASSERT_TRUE(run(is_double ? 0x1e63c020 : 0x1e23c020, is_double));
          ExpectLanes(state, expected, 1);
          if (!is_double) {
            // FCVTN V0.4H,V1.4S, and FCVTN2 preserving the destination low half.
            state.cpu.v[0] = ~__uint128_t{0};
            ASSERT_TRUE(run(0x0e216820, false));
            ExpectLanes(state, expected, 4);
            ASSERT_TRUE(run(0x4e216820, false));
            ExpectLanes(state, expected, 8);
          }
        }
      }
    }
  }
}

template <typename Run>
void Frint(ThreadState& state, Run run) {
  ScopedFpcr fpcr(state);
  struct Case { double input; double nearest; double directed[4]; };
  const Case cases[] = {
      {2.75, 3, {3, 3, 2, 2}}, {-2.75, -3, {-3, -2, -3, -2}},
      {2.5, 2, {2, 3, 2, 2}}, {-2.5, -2, {-2, -2, -3, -2}},
      {3.5, 4, {4, 4, 3, 3}}, {-3.5, -4, {-4, -3, -4, -3}},
      {-0.25, -0.0, {-0.0, -0.0, -1, -0.0}},
      {-0.0, -0.0, {-0.0, -0.0, -0.0, -0.0}},
      {0.0, 0.0, {0, 0, 0, 0}},
  };
  for (unsigned mode = 0; mode < 4; ++mode) {
    for (const auto& c : cases) {
      for (unsigned opcode : {8, 14, 15}) {  // FRINTN / X / I
        for (unsigned type : {0, 1, 3}) {  // S / D / H
          SCOPED_TRACE(::testing::Message() << "mode=" << mode << " input=" << c.input
                                           << " opcode=" << opcode << " type=" << type);
          fpcr.Set(mode);
          double expected = opcode == 8 ? c.nearest : c.directed[mode];
          if (type == 1) SetLanes(state, 1, c.input);
          else if (type == 0) SetLanes(state, 1, static_cast<float>(c.input));
          else {
            // All these test inputs are exactly representable in FP16. Use
            // the separately tested guest conversion to prepare H1.
            SetLanes(state, 1, static_cast<float>(c.input));
            const uint32_t convert = 0x1e23c021;  // FCVT H1,S1
            state.cpu.insn_addr = ToGuestAddr(&convert);
            InterpretInsn(&state);
            SetLanes(state, 1, static_cast<uint16_t>(state.cpu.v[1]));
          }
          uint16_t half_expected = 0;
          if (type == 3) {
            unsigned magnitude = static_cast<unsigned>(std::fabs(expected));
            const uint16_t integers[] = {0, 0x3c00, 0x4000, 0x4200, 0x4400};
            half_expected = integers[magnitude] | (std::signbit(expected) ? 0x8000 : 0);
          }
          state.cpu.v[0] = ~__uint128_t{0};
          ASSERT_TRUE(run(0x1e204020 | (type << 22) | (opcode << 15), false));
          if (type == 1) ExpectLanes(state, expected, 1);
          else if (type == 0) ExpectLanes(state, static_cast<float>(expected), 1);
          else ExpectLanes(state, half_expected, 1);

          // Vector N / X / I encodings, both 64- and 128-bit vectors.
          uint32_t vector = opcode == 8 ? 0x0e218820 : opcode == 14 ? 0x2e219820 : 0x2ea19820;
          if (type == 1) vector |= 1u << 22;
          if (type == 3) vector ^= 0x00580000;  // FP16 two-register-misc namespace
          for (bool q : {false, true}) {
            if (type == 1 && !q) continue;
            ASSERT_TRUE(run(vector | (q ? 1u << 30 : 0), false));
            if (type == 1) ExpectLanes(state, expected, 2);
            else if (type == 0) ExpectLanes(state, static_cast<float>(expected), q ? 4 : 2);
            else ExpectLanes(state, half_expected, q ? 8 : 4);
          }
        }
      }
    }
  }
}

// FRINTA and FCVTAS/FCVTAU round ties away from zero whatever FPCR.RMode says.
// `run` returns false when its tier declines the instruction; the interpreter
// then runs it, as in the real runtime.
template <typename Run>
void TiesAway(ThreadState& state, Run run) {
  ScopedFpcr fpcr(state);
  auto execute = [&](const uint32_t& insn) {
    state.cpu.v[0] = ~__uint128_t{0};
    state.cpu.x[0] = ~uint64_t{0};
    if (run(insn, false)) return;
    state.cpu.insn_addr = ToGuestAddr(&insn);
    InterpretInsn(&state);
  };
  auto check = [&]<typename T, typename S>(T input, T rounded) {
    const bool d = sizeof(T) == 8;
    const uint32_t type = d ? 1u << 22 : 0;
    const S as_signed = static_cast<S>(rounded);
    const S as_unsigned = rounded > 0 ? as_signed : 0;
    SetLanes(state, 1, input);
    execute(0x1e264020 | type);  // FRINTA (scalar)
    ExpectLanes(state, rounded, 1);
    execute(0x6e218820 | type);  // FRINTA .4S / .2D
    ExpectLanes(state, rounded, d ? 2 : 4);
    for (bool is_unsigned : {false, true}) {
      const S expected = is_unsigned ? as_unsigned : as_signed;
      const uint32_t u = is_unsigned ? 1u << 29 : 0;
      // FCVTAS/FCVTAU W0,S1 or X0,D1
      execute(0x1e240020 | type | (d ? 1u << 31 : 0) | (is_unsigned ? 1u << 16 : 0));
      EXPECT_EQ(static_cast<S>(state.cpu.x[0]), expected);
      execute(0x5e21c820 | type | u);  // scalar SIMD
      ExpectLanes(state, expected, 1);
      execute(0x4e21c820 | type | u);  // .4S / .2D
      ExpectLanes(state, expected, d ? 2 : 4);
      if (!d) {
        execute(0x0e21c820 | u);  // .2S
        ExpectLanes(state, expected, 2);
      }
    }
  };
  struct Case { double input, rounded; };
  const Case cases[] = {{0.0, 0}, {0.25, 0}, {0.5, 1}, {0.75, 1}, {1.0, 1}, {1.25, 1},
                        {1.5, 2}, {2.5, 3}, {2.75, 3}, {4194303.5, 4194304}, {8388609, 8388609}};
  for (unsigned mode = 0; mode < 4; ++mode) {
    fpcr.Set(mode);
    for (double sign : {1.0, -1.0}) {
      for (const auto& c : cases) {
        SCOPED_TRACE(::testing::Message() << "mode=" << mode << " input=" << sign * c.input);
        check.template operator()<double, int64_t>(sign * c.input, sign * c.rounded);
        check.template operator()<float, int32_t>(static_cast<float>(sign * c.input),
                                                  static_cast<float>(sign * c.rounded));
      }
      SCOPED_TRACE(::testing::Message() << "mode=" << mode << " largest value below 0.5, sign "
                                        << sign);
      check.template operator()<double, int64_t>(sign * 0x1.fffffffffffffp-2, sign * 0.0);
      check.template operator()<float, int32_t>(static_cast<float>(sign) * 0x1.fffffep-2f,
                                                static_cast<float>(sign) * 0.0f);
    }
    // FP16: 0.5 -> 1, -2.5 -> -3, 0x37ff (largest below 0.5) -> 0.
    const uint16_t halves[][2] = {{0x3800, 0x3c00}, {0xc100, 0xc200}, {0x37ff, 0}, {0xb7ff, 0x8000}};
    for (const auto& h : halves) {
      SCOPED_TRACE(::testing::Message() << "mode=" << mode << " half=" << std::hex << h[0]);
      SetLanes(state, 1, h[0]);
      execute(0x1ee64020);  // FRINTA H0,H1
      ExpectLanes(state, h[1], 1);
      execute(0x6e798820);  // FRINTA V0.8H,V1.8H
      ExpectLanes(state, h[1], 8);
    }
  }
}

// FRECPE/FRSQRTE through `run` (a JIT tier, including its interpreter exit)
// against the interpreter: result bits and FPSR. The estimate depends on the
// exponent and the top 8 fraction bits separately, so sweep each in full.
template <typename Run>
void EstimatesMatchInterpreter(ThreadState& state, Run run) {
  auto sweep = [&]<typename U>(int fraction_bits, U max_exponent, uint32_t type) {
    std::vector<U> inputs;
    auto add = [&](U exponent, U top8, U low) {
      const U bits = exponent << fraction_bits | top8 << (fraction_bits - 8) | low;
      inputs.push_back(bits);
      inputs.push_back(bits | U{1} << (sizeof(U) * 8 - 1));
    };
    const U bias = max_exponent / 2;
    const U low_mask = (U{1} << (fraction_bits - 8)) - 1;
    for (U exponent : {U{1}, bias, bias + 1, max_exponent - 3, max_exponent - 2}) {
      for (U top8 = 0; top8 < 256; ++top8) add(exponent, top8, top8 & 1 ? low_mask : U{0});
    }
    // Includes zero, subnormals, infinities, quiet and signalling NaNs.
    for (U exponent = 0; exponent <= max_exponent; ++exponent) {
      // Doubles: sample the middle exponents, of both parities.
      if (sizeof(U) == 8 && exponent > 4 && exponent < max_exponent - 4 && exponent % 17) continue;
      for (U top8 : {U{0}, U{1}, U{0x3f}, U{0x40}, U{0x80}, U{0xff}}) {
        add(exponent, top8, U{0});
        add(exponent, top8, low_mask);
      }
    }
    constexpr size_t kLanes = 16 / sizeof(U);
    struct Form { uint32_t insn; size_t lanes; };
    const Form forms[] = {{0x5ea1d820 | type, 1}, {0x4ea1d820 | type, kLanes}, {0x0ea1d820, 2}};
    for (const Form& form : forms) {
      if (type != 0 && form.insn == 0x0ea1d820) continue;  // .2S only
      for (uint32_t u : {0u, 1u << 29}) {                  // FRECPE, FRSQRTE
        const uint32_t insn = form.insn | u;
        for (size_t i = 0; i + form.lanes <= inputs.size(); i += form.lanes) {
          __uint128_t source = ~__uint128_t{0};  // unread lanes hold NaNs
          memcpy(&source, &inputs[i], form.lanes * sizeof(U));
          auto execute = [&](bool jit) {
            state.cpu.v[0] = ~__uint128_t{0};
            state.cpu.v[1] = source;
            state.cpu.emulated_fpsr = 0;
            _mm_setcsr(0x1f80);
            if (jit) return run(insn, false);
            state.cpu.insn_addr = ToGuestAddr(&insn);
            InterpretInsn(&state);
            return true;
          };
          ASSERT_TRUE(execute(false));
          const __uint128_t expected = state.cpu.v[0];
          const uint32_t expected_fpsr = state.cpu.emulated_fpsr;
          ASSERT_TRUE(execute(true)) << std::hex << insn;
          ASSERT_TRUE(state.cpu.v[0] == expected)
              << std::hex << insn << " input " << inputs[i] << ": "
              << static_cast<uint64_t>(state.cpu.v[0] >> 64) << ":"
              << static_cast<uint64_t>(state.cpu.v[0]) << ", expected "
              << static_cast<uint64_t>(expected >> 64) << ":" << static_cast<uint64_t>(expected);
          ASSERT_EQ(state.cpu.emulated_fpsr, expected_fpsr)
              << std::hex << insn << " input " << inputs[i];
        }
      }
    }
  };
  const unsigned saved = _mm_getcsr();
  sweep.template operator()<uint32_t>(23, 0xff, 0);
  sweep.template operator()<uint64_t>(52, 0x7ff, 1u << 22);
  _mm_setcsr(saved);
}

template <typename Run>
void HalfArithmetic(ThreadState& state, Run run) {
  ScopedFpcr fpcr(state);
  struct Case { unsigned scalar_op; uint32_t vector; uint16_t a, b, expected[4]; };
  const Case cases[] = {
      {2, 0x0e421420, 0x3c00, 0x1200, {0x3c01, 0x3c01, 0x3c00, 0x3c00}}, // add 3/4096
      {2, 0x0e421420, 0x3c00, 0x0c00, {0x3c00, 0x3c01, 0x3c00, 0x3c00}}, // add 1/4096
      {3, 0x0ec21420, 0x3c00, 0x8c00, {0x3c00, 0x3c01, 0x3c00, 0x3c00}}, // subtract -1/4096
      {0, 0x2e421c20, 0x3c01, 0x3c01, {0x3c02, 0x3c03, 0x3c02, 0x3c02}}, // multiply
      {1, 0x2e423c20, 0x3c00, 0x4200, {0x3555, 0x3556, 0x3555, 0x3555}}, // divide by 3
      {2, 0x0e421420, 0x7bff, 0x4c00, {0x7c00, 0x7c00, 0x7bff, 0x7bff}}, // overflow midpoint
      {0, 0x2e421c20, 0x0001, 0x3800, {0x0000, 0x0001, 0x0000, 0x0000}}, // underflow midpoint
  };
  for (unsigned mode = 0; mode < 4; ++mode) {
    for (const auto& c : cases) {
      for (bool negative : {false, true}) {
        SCOPED_TRACE(::testing::Message() << "mode=" << mode << " op=" << c.scalar_op
                                         << " negative=" << negative << " a=" << c.a);
        fpcr.Set(mode);
        unsigned magnitude_mode = negative && (mode == 1 || mode == 2) ? 3 - mode : mode;
        uint16_t expected = c.expected[magnitude_mode] | (negative ? 0x8000 : 0);
        SetLanes(state, 1, static_cast<uint16_t>(c.a ^ (negative ? 0x8000 : 0)));
        SetLanes(state, 2, static_cast<uint16_t>(c.b ^ (negative && c.scalar_op >= 2 ? 0x8000 : 0)));
        ASSERT_TRUE(run(0x1ee20820 | (c.scalar_op << 12), false));
        ExpectLanes(state, expected, 1);
        for (bool q : {false, true}) {
          ASSERT_TRUE(run(c.vector | (q ? 1u << 30 : 0), false));
          ExpectLanes(state, expected, q ? 8 : 4);
        }
      }
    }
  }
}

}  // namespace berberis::fp_rounding_test
#endif  // BERBERIS_TEST_UTILS_ARM64_FP_ROUNDING_H_
