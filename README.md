# Leptronator

Leptronator is an open-source ARM64-to-x86_64 native bridge for Android.
It lets an x86_64 Android 14 system run apps that ship only ARM64
(`arm64-v8a`) native code. Android loads it as the system's native bridge
(`libberberis_arm64.so`).

It is based on [Digitalis](https://github.com/DigitalisX64/platform_frameworks_libs_binary_translation),
which adds an ARM64 guest to
[AOSP Berberis](https://android.googlesource.com/platform/frameworks/libs/binary_translation),
and is adapted for [Lepton](https://github.com/pjohno/lepton-x86_64) and
Android 14. It is not an official Google, Valve or Digitalis project, and
it is not affiliated with, endorsed by or certified by any of them.

**Status: experimental.** It runs the tested apps and test suites listed
below. It is not a general ARM64 compatibility layer, and many apps have
never been tried.

## Lineage

- **Berberis** (AOSP, Apache-2.0) is Google's binary translation framework.
- **Digitalis** builds on Berberis and adds an ARM64 frontend: decoder,
  interpreter, lite translator, heavy optimiser, ARM64 guest ABI and
  translator-side proxies for Android APIs. It targets Android 16 and 17.
- **Leptronator** is Digitalis `android16` at
  `246557a31ba5ba055b897d377fb8ced8afbcb5be`, with its full Git history,
  plus our commits on top. Internal names (`berberis`, `libberberis_*`)
  are kept on purpose, so that the divergence from Digitalis stays small
  and easy to review.

Our changes are `git log 246557a31ba5ba055b897d377fb8ced8afbcb5be..main`.
They fall into four groups:

- **Android 14 build.** The translator builds inside an Android 14
  (`android-14.0.0_r75`) tree. Route A links a translator-private static
  libc++ 18 (from the tree's `clang-r510928` toolchain) and keeps its
  symbols out of the dynamic symbol table, so no platform library is
  replaced. The host test suite builds for the 64-bit host.
- **Guest-visible behaviour.** A single ARM64 CPU model drives AT_HWCAP,
  the guest `/proc/self/auxv` and `/proc/cpuinfo`, a generated
  `/system/etc/cpuinfo.arm64.txt` and the emulated ID registers. Other
  changes: dirfd-aware procfs views and `openat2`, the AT_RANDOM bytes kept
  on the guest stack, and wrapping of guest function pointers passed to
  `RegisterNatives` on Android 14.
- **Changes adapted from [Teto](https://github.com/denialwm/teto)** by
  Doctor Logix, who remains their author: FPCR rounding and FP16 handling,
  ARM64 breakpoint (`BRK`/`SIGTRAP`) and ptrace register sets, and an
  opt-in policy for large anonymous memory reservations, off by default.
- **Diagnostics and audits.** Host backtraces for fatal signals, payload
  C++ ABI and ELF dependency audits, a Soong reference check and a host
  test runner (`leptronator/tools/`).

The companion repository
[platform_frameworks_libs_native_bridge_support](https://github.com/pjohno/platform_frameworks_libs_native_bridge_support)
provides the ARM64 guest side: the guest linker, guest bionic, the guest
halves of proxied libraries (including Vulkan) and the proxy generators.

## Relationship to Lepton

[Lepton](https://github.com/pjohno/lepton-x86_64) runs Android 14 apps in
containers on x86_64 Linux PCs and the Steam Deck. Its build fetches exact,
tested commits of this repository and of native_bridge_support (pinned by
full hash in Lepton's `image-14/leptronator/sources.lock`), compiles them
in its Android 14 tree, audits the result and installs it as the bundle's
native bridge.

Ownership is split this way:
- Translator engine, JIT, CPU model, syscalls, signals, memory and
  translator-side proxies: this repository.
- Guest bionic, guest linker, proxy generation and native bridge product
  packages: native_bridge_support.
- Product configuration, payload collection and injection, images,
  bundles and end-to-end tests: Lepton.

## Supported platform

- Android 14 (API 34), `android-14.0.0_r75`, x86_64. Only Lepton's tree
  has been tested; a stock r75 tree should behave the same.
- Guest: 64-bit ARM (`arm64-v8a`) apps. 32-bit ARM (`armeabi-v7a`) is
  not supported.
- Host CPU: x86_64. The tested CPUs are listed below. The heavy tier uses
  F16C when the host has it.

## Graphics

- **OpenGL ES:** guest `libEGL`/`libGLESv*` calls are forwarded to the host
  drivers. Tested with ES 3.0+ pixel-readback fixtures, Unity games and
  SuperTuxKart (ES 3.2 through ANGLE).
- **Vulkan:** guest `libvulkan` calls are forwarded through generated
  proxies. The guest sees at most Vulkan 1.3. Tested with a fixture that
  covers instance and device creation, function lookup, `pNext` chains,
  surfaces and swapchains, shader rendering, pixel readback,
  synchronisation and presentation, and with SuperTuxKart's Vulkan
  renderer. Not every Vulkan command or extension has been exercised.

## Tested

Host: `berberis_arm64_host_tests`, Digitalis's ARM64 suite (decoder,
interpreter, both JIT tiers, differential fuzzers, kernel API emulation),
passes on all three machines below. See
[BUILDING.md](leptronator/docs/BUILDING.md#host-regression-suite) for the
known skips.

On Android 14 in Lepton:

| Machine | CPU | GPU and driver |
|---|---|---|
| Desktop PC | Intel Core i7-8700 | AMD Radeon RX 6700 XT, Mesa RADV |
| Desktop PC | Intel Core i5-9500 | Intel UHD Graphics 630, Mesa ANV |
| Steam Deck | AMD Zen 2 (Van Gogh APU) | AMD Van Gogh, Mesa RADV |

On all three, the test fixtures pass: ARM64 JNI arithmetic and NEON
checks against Java results, CPU checks (JNI registration and callbacks,
FPCR, NaN and subnormals, atomics, TLS, `SIGTRAP`/`BRK`, virtual memory,
dynamic loading), a Go runtime probe, and the GLES and Vulkan pixel
fixtures. Games:
- SuperTuxKart 1.5 (GLES and Vulkan) on the RX 6700 XT;
- with Google Play Services:
  - Crossy Road reached gameplay on the Steam Deck and on the RX 6700 XT PC;
  - Subway Surfers reached gameplay on the Steam Deck, and passed its age
    check and relaunched on the RX 6700 XT PC.

The comparison runs against Google's NDK translator found similar frame
rates in SuperTuxKart, in one run per mode. That is not enough to claim a
performance difference in either direction.

## Current limitations

- Experimental: only the apps above have been tested. Other apps may fail
  to start, misbehave or crash.
- Not shipped in Lepton payloads:
  - the camera2 NDK proxy, which needs Android 16 APIs;
  - the NNAPI proxy, because Lepton's image has no `libneuralnetworks.so`;
  - Digitalis's guest `libgui` stub, which reports success without doing
    anything.
- CPU features are reported conservatively from one model (Cortex-A55
  identity): fp, asimd, aes, pmull, sha1, sha2, crc32, atomics and cpuid
  (reads of the ID registers, which show the same features). FP16, dot
  product, RDM and LRCPC are not advertised yet.
- Vulkan is capped at 1.3 in the guest, with the coverage described above.
- Performance has been measured only in small samples, and there is no
  sustained benchmarking yet.

## Building

Leptronator is built with Soong inside an Android 14 tree, at
`frameworks/libs/binary_translation`, with native_bridge_support at
`frameworks/libs/native_bridge_support`. It needs the tree's
`clang-r510928` (clang 18) prebuilt. See
[leptronator/docs/BUILDING.md](leptronator/docs/BUILDING.md).

To build it as part of a Lepton bundle, follow Lepton's `BUILDING.md`. The
Lepton build fetches both repositories anonymously from their canonical
HTTPS URLs.

## Contributing and security

See [CONTRIBUTING.md](CONTRIBUTING.md) and [SECURITY.md](SECURITY.md).

## Licensing and attribution

Apache License 2.0; see [LICENSE](LICENSE) and [NOTICE](NOTICE).
Separately licensed and third-party material, such as the MIT audit scripts
and open-source code fragments in upstream tests, is listed with full
licence texts in [LICENSES/](LICENSES/README.md).
- Berberis source keeps its AOSP copyright notices, and Digitalis-added
  source keeps Digitalis's notices.
- Upstream files that we changed carry a modification notice after their
  licence header.
- Original authorship is preserved in the Git history.
- [leptronator/docs/PROVENANCE.md](leptronator/docs/PROVENANCE.md) records
  the licensing evidence, including the Digitalis files that have no
  individual licence header.

Our commits are by the project maintainer (`pjohno`) and were developed
with AI assistance (Anthropic's Claude). [HISTORY.md](leptronator/docs/HISTORY.md)
records the 2026-12-03 authorship correction.

The original Berberis README is kept as [README.berberis.md](README.berberis.md).

Android and Berberis are projects and/or trademarks of Google LLC. Arm,
AArch64 and NEON are trademarks of Arm Limited. Vulkan and OpenGL ES are
trademarks of the Khronos Group.
