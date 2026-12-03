# Contributing

Thank you for your interest. This guide covers Leptronator and its
companion repository
[platform_frameworks_libs_native_bridge_support](https://github.com/pjohno/platform_frameworks_libs_native_bridge_support).

## Where a change belongs

| Change | Repository |
|---|---|
| Translation engine, JIT, CPU features, syscalls, signals, memory, JNI, translator-side proxies, Android 14 build adaptations, payload audits | Leptronator |
| Guest bionic, guest linker, proxy generation, native bridge product packages | native_bridge_support |
| Product configuration, payload collection and injection, images, bundles, end-to-end tests | [Lepton](https://github.com/pjohno/lepton-x86_64) |

A change that spans both translator repositories needs a matching pair of
commits that builds together.

## Engineering principles

- Fix behaviour in source. Do not patch binaries, add silent no-op stubs
  or false-success returns, or disable the check that found a problem.
- Advertise a CPU feature or API only when it works and has a regression
  test.
- Keep the divergence from Digitalis and AOSP small and easy to rebase.
  Keep the existing names (`berberis`, `libberberis_*`).
- Optimise only on the basis of measurements, with regression tests.

[CLAUDE.md](CLAUDE.md) sets out these rules in full. It is also the
instruction file for AI-assisted development.

## Licensing of contributions

Contributions are accepted under the Apache License 2.0, except the audit
scripts in `leptronator/tools/*.py`, which are MIT. This is the same
inbound and outbound licence ("inbound = outbound").
- New files carry `SPDX-License-Identifier: Apache-2.0` (or `MIT` for the
  audit scripts).
- Keep every existing copyright and licence notice.
- When you change an upstream AOSP or Digitalis file, add or keep the
  modification notice after its licence header ("Modified by The
  Leptronator contributors for Android 14 (API 34); see the Git history for
  the changes.").
- Do not add code, data or binaries that cannot be redistributed under
  these terms. That includes material from proprietary apps, Google's NDK
  translator, or projects without a compatible licence. See
  [PROVENANCE.md](leptronator/docs/PROVENANCE.md#safeguards).

## Making a change

1. Build and test inside an Android 14 tree, as described in
   [BUILDING.md](leptronator/docs/BUILDING.md).
2. Run `berberis_arm64_host_tests` with
   `leptronator/tools/run-host-tests.sh`. For runtime changes, also run
   Lepton's device fixtures.
3. Keep each commit focused, and explain why in its message.
4. Open a pull request against `main`.

AI-assisted contributions are welcome. Say so in the commit message, for
example with a `Co-Authored-By` trailer, and review the change as you
would your own.
