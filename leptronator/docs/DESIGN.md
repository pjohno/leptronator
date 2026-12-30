# Where Leptronator comes from and how it fits together

Its lineage, what we changed, and how the work is split with Lepton and
native_bridge_support. Licensing evidence is in [PROVENANCE.md](PROVENANCE.md).

## Lineage

- **Berberis** (AOSP, Apache-2.0) is Google's binary translation framework.
- **Digitalis** builds on Berberis and adds an ARM64 frontend: decoder,
  interpreter, lite translator, heavy optimiser, ARM64 guest ABI and
  translator-side proxies for Android APIs. It targets Android 16 and 17.
- **Leptronator** is Digitalis `android16`, with its full Git history, plus
  our changes. It started from `246557a31ba5ba055b897d377fb8ced8afbcb5be`
  and was last merged up to `f0b31d1e75a6fc4e982571f67650af5f46620d51` on
  2026-12-28. Internal names (`berberis`, `libberberis_*`)
  are kept on purpose, so that the divergence from Digitalis stays small
  and easy to review.

Our changes are `git log f0b31d1e75a6fc4e982571f67650af5f46620d51..main`.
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
