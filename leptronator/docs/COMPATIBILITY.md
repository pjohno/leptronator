# What Leptronator supports, and what was tested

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
[BUILDING.md](BUILDING.md#host-regression-suite) for the known skips.

These results are from before the Digitalis merge of 2026-12-28. Since the
merge, the host suite, four ARM64 test apps and several games have been run
on the RX 6700 XT PC only.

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

- Experimental: only a small number of apps have been tested. Other apps may fail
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
