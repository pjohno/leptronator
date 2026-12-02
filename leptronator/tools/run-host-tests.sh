#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# Run the ARM64 host regression suite (berberis_arm64_host_tests) built in an
# Android 14 AOSP tree, and keep its log and gtest XML.
#
#   run-host-tests.sh AOSP_TOP RESULTS_DIR [gtest options...]
#
# Build first, inside the tree: m berberis_arm64_host_tests
# Exit status is the suite's. A summary line is printed at the end.
#
# Expected skips: Arm64HeavyOptimizerFrontendTest.FcmpHBailsWithoutF16C and
# .FmaxvVecHBailsWithoutF16C check the fallback used on hosts *without*
# F16C (the heavy tier bails FP16 compares/reductions to the lite tier).
# They skip on hosts that have F16C, which includes every x86_64 CPU tested
# so far (Coffee Lake, Zen 2).
set -Eeuo pipefail

top=${1:?AOSP_TOP}; out=${2:?RESULTS_DIR}; shift 2
bin=$top/out/host/linux-x86/testcases/berberis_arm64_host_tests/x86_64/berberis_arm64_host_tests
[[ -x "$bin" ]] || { echo "Not built: $bin (m berberis_arm64_host_tests)" >&2; exit 2; }
mkdir -p "$out"
rev=$(git -C "$top/frameworks/libs/binary_translation" rev-parse --short=12 HEAD 2>/dev/null || echo unknown)
tag=arm64-host-tests-$rev-$(date -u +%Y%m%dT%H%M%SZ)
rc=0
# The suite reads its data files relative to the binary's directory.
(cd "$(dirname "$bin")" && ./berberis_arm64_host_tests --gtest_output="xml:$out/$tag.xml" "$@") \
    > "$out/$tag.log" 2>&1 || rc=$?
grep -E '^\[  (PASSED|FAILED|SKIPPED) +\]|tests from .* test suites ran' "$out/$tag.log" | grep -v '^\[  SKIPPED \] Arm64' || true
grep -E '^\[  FAILED  \] ' "$out/$tag.log" | head -50 || true
echo "Results: $out/$tag.{log,xml} (rc=$rc, revision $rev)"
exit "$rc"
