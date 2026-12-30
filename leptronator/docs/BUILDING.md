# Building and integrating Leptronator

Leptronator is built with Soong inside an Android 14 AOSP tree, like any
other platform project. It is not a standalone build, and does not try to
be one.

## Required revisions

| Path in the AOSP tree | Repository | Revision |
|---|---|---|
| (the tree itself) | AOSP `android-14.0.0_r75` (`AP2A.240805.005.S4`) | tested in Lepton's tree: r75 plus Lepton's local manifests |
| `frameworks/libs/binary_translation` | this repository | a tested `main` commit (consumers pin a full SHA) |
| `frameworks/libs/native_bridge_support` | `pjohno/platform_frameworks_libs_native_bridge_support` | the `main` commit tested with it |
| `prebuilts/clang/host/linux-x86/clang-r510928` | in the r75 manifest | clang 18, `_LIBCPP_VERSION 180000` |

A stock r75 tree should work the same, but only Lepton's tree has been
tested. Both repositories replace the tree's existing projects at those
paths. Nothing else in the tree is modified.

## Compiler and C++ library (Route A)

Android 14's platform libc++ (version 8000) predates the C++20 library
features the translator needs. Route A therefore makes these changes:

- Every Berberis module's `android_x86_64` variant uses `stl: "none"` with
  the libc++ 18 headers and the static no-exceptions archives
  (`libc++_static_noexcept.a`, `libc++abi_noexcept.a`) from
  `clang-r510928/android_libc++/platform_noexcept/x86_64`. Berberis is
  built with `-fno-exceptions -fno-rtti`, so no unwinder is needed.
- `system/libbase` and `system/libziparchive` are rebuilt from their
  unchanged sources against libc++ 18 (`libleptronator_base_cxx18`,
  `libleptronator_ziparchive_cxx18`) and replace the platform archives
  through `exclude_static_libs`.
- `--exclude-libs` keeps the libc++, libc++abi, zlib and ziparchive
  archive symbols local. `leptronator_hide_cxx_runtime.map` also makes the
  `std::` template instances that `libberberis_arm64.so` emits local.
- Host build tools (`linux_glibc_x86_64` code generators) use the host
  libc++ 18 from the same prebuilt. They never ship.
- The platform `libc++.so` is not replaced or changed.

The modules live in `leptronator/cxx18/`. They reach the prebuilt and the
libbase/libziparchive sources through committed relative symlinks, so the
repository must sit at `frameworks/libs/binary_translation`. To check the
links against your tree:

    frameworks/libs/binary_translation/leptronator/cxx18/update-links.sh --check

## Product configuration

The tree needs an x86_64 product with an ARM64 native-bridge guest
architecture. Lepton uses:

    # BoardConfig.mk (on top of the x86_64 board)
    TARGET_NATIVE_BRIDGE_ARCH := arm64
    TARGET_NATIVE_BRIDGE_ARCH_VARIANT := armv8-a
    TARGET_NATIVE_BRIDGE_CPU_VARIANT := generic
    TARGET_NATIVE_BRIDGE_ABI := arm64-v8a

    # product .mk (on top of the x86_64 product)
    $(call inherit-product, frameworks/libs/binary_translation/enable_arm64_to_x86_64.mk)

The product is used only to build the modules below. Lepton then injects
the resulting files into its existing rootfs. It does not build a full
image with this product.

## Module targets

Build output paths with `m` (for example `m out/target/product/<device>/system/lib64/libberberis_arm64.so`).

- **Host (x86_64):**
  - `system/lib64/libberberis_arm64.so` and `libberberis_exec_region.so`;
  - the proxies `system/lib64/libberberis_proxy_<lib>.so` for `libaaudio`,
    `libamidi`, `libandroid`, `libandroid_runtime`, `libbinder_ndk`, `libc`,
    `libEGL`, `libGLESv1_CM`, `libGLESv2`, `libGLESv3`, `libjnigraphics`,
    `libm`, `libmediandk`, `libnativehelper`, `libnativewindow`,
    `libOpenMAXAL`, `libOpenSLES` and `libwebviewchromium_plat_support`,
    plus `libneuralnetworks` where the host has NNAPI.
- **Guest (AArch64, from native_bridge_support and Android 14 sources):**
  - `system/bin/arm64/linker64`, `system/bin/arm64/app_process64` and
    `system/etc/ld.config.arm64.txt`;
  - in `system/lib64/arm64/`: `libnative_bridge_vdso`, `ld-android`,
    `libandroidicu`, `libcompiler_rt`, `libcrypto`, `libcutils`, `libdl`,
    `libdl_android`, `libicu`, `liblog`, `libm`, `libsqlite`, `libssl`,
    `libstdc++`, `libsync`, `libutils`, `libz`, `libc++`;
  - the guest halves of the proxied libraries above.

  Dependencies pulled in by these targets add `libbase`, `libicui18n`,
  `libicuuc` and `libvndksupport`, for 39 guest libraries in total.

`libcamera2ndk` and `libvulkan` proxies do not build for API 34 yet. Use
`NINJA_ARGS="-k 0"` if you build the whole proxy set.

## Payload contents

A payload is the files above at their rootfs paths. It must not contain:
- the `libvulkan`, `libcamera2ndk` and (without host NNAPI)
  `libneuralnetworks` proxies, or their guest libraries, since a modified
  guest library without its proxy cannot work;
- Digitalis's `libgui` guest stub (false-success stub);
- `berberis.rc`, `binfmt_misc/*` or `berberis_program_runner*`, or
  `ro.enable.native.bridge.exec`.

The rootfs needs the upstream native-bridge properties from
`enable_arm64_to_x86_64.mk`, except exec support:
`ro.dalvik.vm.native.bridge=libberberis_arm64.so`,
`ro.dalvik.vm.isa.arm64=x86_64` and `ro.berberis.flags=disable-ir-check`.
It also needs `arm64-v8a` added to the 64-bit ABI lists.

Lepton's collector and injector
(`image-14/tests/leptronator/tools/` in Lepton) apply these rules and
record checksums and provenance.

## Audits (run on every payload)

    R=prebuilts/clang/host/linux-x86/clang-r510928/bin/llvm-readelf
    T=frameworks/libs/binary_translation/leptronator/tools
    python3 $T/cxx_abi_audit.py --payload PAYLOAD_DIR --readelf $R --json audit.json
    PATH=$(dirname $R):$PATH python3 $T/elfdeps.py --payload PAYLOAD_DIR --rootfs ROOTFS --json elfdeps.json

- `cxx_abi_audit.py` must report `RESULT: PASS`: no `libc++.so` NEEDED, and
  no exported or undefined libc++/libc++abi symbols in any host DSO.
- `elfdeps.py` reports every NEEDED entry or strong undefined symbol not
  provided by the rootfs or the payload. These are known and expected:
  - `linux-vdso.so.1` (the SONAME of `libnative_bridge_vdso.so`);
  - `libnativehelper` versioned references, which bind to the ART APEX's
    unversioned definitions;
  - weak hooks (BoringSSL allocator, `libutils` `CallStack`).

## Basic runtime verification

With the payload in an Android 14 rootfs:
- an ARM64-only APK installs with `primaryCpuAbi=arm64-v8a`;
- logcat shows `Initialized Berberis (aarch64)` from the app's own PID;
- the app's `/proc/self/maps` shows the guest `linker64`, the guest
  libraries and `libberberis_arm64.so`, and no other translator;
- known-answer JNI results match;
- an x86_64 control app runs natively, with no `Initialized Berberis`.

Lepton's smoke APKs and its `tests/runtime/run-apk.sh` harness automate
these checks.

## Host regression suite

`berberis_arm64_host_tests` is Digitalis's ARM64 suite, built for the
x86_64 host. It covers:
- the decoder (an objdump differential over 48,032 encodings);
- the interpreter, and the lite and heavy JIT tiers;
- the JIT-versus-interpreter differential fuzzers and tier coverage;
- kernel API emulation, signal and ucontext layout, and proxy unit tests.

    m berberis_arm64_host_tests
    frameworks/libs/binary_translation/leptronator/tools/run-host-tests.sh "$PWD" RESULTS_DIR

**Baseline (2026-12-28, Coffee Lake):** 3,920 run, 3,910 pass, 0 fail, 10
skipped:
- `FcmpHBailsWithoutF16C` and `FmaxvVecHBailsWithoutF16C` check the heavy
  tier's fallback on hosts *without* F16C, and five software-FMA tests need
  a host *without* FMA. Coffee Lake and Zen 2 have both.
- `GuestThreadManager.AttachCurrentThreadDoesNotLeak` and
  `.GlibcHostPthreadRecordSurvivesReattach` need a bionic build or an
  unattached main thread.
- `Arm64MmapNoreserveTest.UnrealSizedArena...` tests an opt-in policy. Run
  it with `BERBERIS_FLAGS=android-mmap-noreserve`.

To build for Android 14, the suite is 64-bit host only and uses Route A
on the host as well: libc++ 18 builds of gtest, gmock and libbase, with
the static runtime kept out of `.dynsym`.

Host results do not establish device-side correctness. They do not
exercise bionic, the guest linker, proxies, JNI, signals delivered by a
real kernel to a guest, or the app process environment.

## Known limitations

See [COMPATIBILITY.md](COMPATIBILITY.md#current-limitations): no camera2 NDK proxy for
API 34, no NNAPI proxy where the image lacks `libneuralnetworks.so`, Vulkan
capped at 1.3 in the guest, a conservative CPU feature set, and testing so
far limited to the apps and fixtures listed there.
