<h1>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="extra/artwork/leptronator-wordmark-dark.svg">
    <img src="extra/artwork/leptronator-wordmark-light.svg" alt="Leptronator" width="360">
  </picture>
</h1>

**Run ARM64 Android apps on x86_64 Android.**

Leptronator is an open-source ARM64-to-x86_64 native bridge for Android 14. It
translates the native code of apps that ship only for ARM64 (`arm64-v8a`), so
they can run on an x86_64 PC or the Steam Deck.

It is built into [Lepton](https://github.com/pjohno/lepton-x86_64): **to use it,
install Lepton**. This repository is the translator's source code.

> **Experimental.** A small number of apps have been tested, and compatibility
> varies. 32-bit ARM apps are not supported. See
> [what works](leptronator/docs/COMPATIBILITY.md).

## Based on

- [Berberis](https://android.googlesource.com/platform/frameworks/libs/binary_translation),
  Google's binary translation framework in AOSP
- [Digitalis](https://github.com/DigitalisX64/platform_frameworks_libs_binary_translation),
  which adds the ARM64 translator to Berberis
- Changes adapted from [Teto](https://github.com/denialwm/teto) by Doctor Logix

Leptronator adapts them for Android 14 and Lepton. It is an independent project,
not affiliated with, endorsed by or certified by Google, Valve or Digitalis.

## Documentation

| Guide | Contents |
| --- | --- |
| [Compatibility](leptronator/docs/COMPATIBILITY.md) | Supported platform, graphics, tested machines and apps, limitations |
| [Design](leptronator/docs/DESIGN.md) | Where it comes from, what we changed, how it fits with Lepton |
| [Building](leptronator/docs/BUILDING.md) | Building in an Android 14 tree, and running the tests |
| [Provenance](leptronator/docs/PROVENANCE.md) and [history](leptronator/docs/HISTORY.md) | Sources, licensing evidence and authorship |
| [Contributing](CONTRIBUTING.md) and [security](SECURITY.md) | Sending changes, reporting problems |
| [Berberis README](README.berberis.md) | The original upstream README |

The ARM64 guest libraries are in a companion repository,
[native_bridge_support](https://github.com/pjohno/platform_frameworks_libs_native_bridge_support).

## Licence

Apache License 2.0: see [LICENSE](LICENSE) and [NOTICE](NOTICE). Third-party
material is listed in [LICENSES/](LICENSES/README.md). Upstream copyright
notices and Git authorship are kept, and upstream files we changed say so. Our
changes were developed with AI assistance (Anthropic's Claude).

Android and Berberis are projects and/or trademarks of Google LLC. Arm,
AArch64 and NEON are trademarks of Arm Limited. Vulkan and OpenGL ES are
trademarks of the Khronos Group.
