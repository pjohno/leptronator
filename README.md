# Leptronator

Leptronator is an experimental ARM64-to-x86_64 binary translator for
Android. It lets an x86_64 Android system run apps that ship only ARM64
(`arm64-v8a`) native code, by loading as the system's native bridge
(`libberberis_arm64.so`).

It is an independent derivative of
[Digitalis](https://github.com/DigitalisX64/platform_frameworks_libs_binary_translation),
which adds an ARM64 guest to
[AOSP Berberis](https://android.googlesource.com/platform/frameworks/libs/binary_translation).
It is not an official Google, Valve or Digitalis project, and it is not
affiliated with, endorsed by or certified by any of them.

**Status: experimental.** Not production-ready. See "Current limitations".

## Relationship to Digitalis and Berberis

- **Berberis** (AOSP, Apache-2.0) is Google's binary translation framework
  for running riscv64 Android code on x86_64.
- **Digitalis** builds on Berberis and adds an ARM64 frontend: decoder,
  interpreter, lite translator, heavy optimiser, ARM64 guest ABI, and
  translator-side proxies for Android APIs. It targets Android 16 and 17.
- **Leptronator** is Digitalis `android16` at
  `246557a31ba5ba055b897d377fb8ced8afbcb5be`, with its full Git history,
  plus a small set of commits that build it inside an **Android 14**
  (API 34) tree. Translation-engine source is unchanged so far. Internal
  names (`berberis`, `libberberis_*`) are kept on purpose so that the
  divergence from Digitalis stays small and easy to review.

The guest-side support libraries (guest linker, guest bionic, proxy
generators) come from the companion repository
[platform_frameworks_libs_native_bridge_support](https://github.com/pjohno/platform_frameworks_libs_native_bridge_support),
which is AOSP's project of that name plus Android 14 patches.

## Why Android 14

Leptronator exists for [Lepton](https://github.com/pjohno/lepton-x86_64),
which runs Android apps in containers on x86_64 Linux PCs and the Steam
Deck. Lepton's Android image is Android 14 (`android-14.0.0_r75`). Digitalis
expects Android 16 platform libraries, so its published binaries cannot be
loaded there. Leptronator builds the translator against the Android 14
platform instead of transplanting Android 16 components into it.

Lepton consumes pinned, tested revisions of this repository. Lepton owns the
product configuration, payload injection, images and end-to-end testing;
this repository owns the translator.

## What is in this repository

| Path | What |
|---|---|
| everything except `leptronator/` | Digitalis/Berberis translator source (upstream history) |
| `leptronator/cxx18/` | Route A: translator-private static libc++ 18 modules, with `libbase` and `libziparchive` rebuilt against it |
| `leptronator_hide_cxx_runtime.map` | Version script that keeps libc++ symbols out of the translator's dynamic symbol table |
| `leptronator/tools/` | Payload C++ ABI audit, ELF dependency audit, Soong reference check |
| `leptronator/docs/` | Build and integration guide, provenance record |

Our changes are separate commits on top of the Digitalis revision:
`git log 246557a31ba5ba055b897d377fb8ced8afbcb5be..main`.

## Building and testing

Leptronator is built inside an Android 14 AOSP tree, checked out at
`frameworks/libs/binary_translation`, with the companion
`native_bridge_support` repository at `frameworks/libs/native_bridge_support`.
It needs the tree's own `clang-r510928` (clang 18) prebuilt. See
[leptronator/docs/BUILDING.md](leptronator/docs/BUILDING.md) for revisions,
product configuration, module targets, payload contents, audits and basic
runtime checks.

## Tested so far

On the x86_64 host: `berberis_arm64_host_tests` passes in full (see
[BUILDING.md](leptronator/docs/BUILDING.md#host-regression-suite)).

On Android:

One test: an ARM64-only JNI smoke-test APK (no `DT_NEEDED`; `rbit`, `umulh`,
`clz` and NEON `cnt`/`addv`). It made 800,054 calls and compared every result
with Java. The translator was loaded through the native bridge in an
isolated Lepton container. ARM64 JNI execution has passed on:

| CPU | GPU and driver present |
|---|---|
| Intel Core i7-8700 (Coffee Lake) | AMD RX 6700 XT, Mesa RADV |
| Intel Core i5-9500 (Coffee Lake) | Intel UHD 630, Mesa ANV |
| AMD Zen 2 (Steam Deck) | AMD Van Gogh, Mesa RADV |

The smoke test does no rendering. The GPUs were present, but graphics
through the translator has **not** been tested.

## Current limitations

- Experimental. Instruction-level correctness is covered by Digitalis's
  host regression suite, which passes in full on Android 14 builds (3,793
  tests: decoder, interpreter, both JIT tiers, differential fuzzers).
  Device-side correctness has only been checked by a small JNI smoke test.
  Floating-point modes, threads, signals and memory behaviour inside
  Android are still being tested.
- **Vulkan:** the `libvulkan` proxy does not yet build for API 34 (its
  tables reference Vulkan 1.4 entry points) and is not shipped.
- **OpenGL ES:** basic rendering is verified, but nothing beyond it. An
  ARM64 test app checks EGL, ES 3.0 contexts, shaders, buffers, textures,
  FBOs, window surfaces and repeated context create/destroy, all with exact
  readback of the rendered pixels and a screenshot of the displayed output.
  It passed on all three machines below. No games or complex GLES apps have
  been tested.
- **Camera:** the `libcamera2ndk` proxy uses Android 16 APIs; not shipped.
- **NNAPI:** the proxy is not shipped where the host has no
  `libneuralnetworks.so` (as on Lepton).
- Digitalis's `libgui` guest stub returns success without doing anything,
  so it is not shipped.
- **CPU features:** reported conservatively from one model: fp, asimd,
  aes, pmull, sha1, sha2, crc32 and atomics, on a Cortex-A55 identity.
  `getauxval`, `/proc/self/auxv`, `/proc/cpuinfo` and MIDR_EL1 agree.
  FP16, dot product, RDM, LRCPC and the CPUID register interface are not
  advertised yet.
- No compatibility claims for games or other apps. Performance has not
  been compared with other translators.

## Licensing and attribution

Apache License 2.0; see [LICENSE](LICENSE) and [NOTICE](NOTICE).
Separately licensed and third-party material (MIT audit scripts, and
open-source code fragments in upstream tests) is listed in
[LICENSES/](LICENSES/README.md) with full licence texts.
- Berberis source keeps its AOSP copyright notices.
- Digitalis-added source carries Digitalis's notices.
- Original authorship is preserved in the Git history.
- [leptronator/docs/PROVENANCE.md](leptronator/docs/PROVENANCE.md) records
  the licensing evidence and the files that have no individual header.

The original Berberis README is kept as [README.berberis.md](README.berberis.md).

Android and Berberis are projects and/or trademarks of Google LLC. Arm,
AArch64 and NEON are trademarks of Arm Limited. Vulkan and OpenGL ES are
trademarks of the Khronos Group.
