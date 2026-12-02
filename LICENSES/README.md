# Third-party and separately licensed material

The repository as a whole is under the Apache License 2.0 (`../LICENSE`);
see `../NOTICE` for attribution. The texts below apply to the listed parts.

| Material | Where | Licence text |
|---|---|---|
| Audit scripts | `leptronator/tools/{cxx_abi_audit,elfdeps,bp_refs}.py` | `MIT-leptronator-tools.txt` |
| Machine-code fragments compiled from LLVM libc++ (`__codecvt_utf8_utf16` engine and wrapper, SSO destructor guard) | `lite_translator/arm64_to_x86_64/lite_translate_region_exec_tests.cc` (test only) | `LLVM-Apache-2.0-WITH-LLVM-exception.txt` |
| Machine-code fragments compiled from MapLibre Native (`mbgl::android::FileSource::getAPIBaseUrl` regions) | same file (test only) | `MapLibre-Native-BSD-2-Clause.txt` |
| Machine-code fragment of bionic's `__memset_aarch64` (Arm optimized-routines) | same file (test only) | `Arm-optimized-routines-MIT-OR-Apache-2.0-WITH-LLVM-exception.txt` |
| Machine-code fragment of bionic's `strtoumax` (`libc/bionic/strtol.cpp`) | same file (test only) | `bionic-strtol-BSD-3-Clause.txt` |
| Decoder corpus: isolated instruction encodings sampled from AOSP builds and Digitalis's open-source sample apps | `decoder/arm64_test/arm64_decoder_encodings.txt` (test only) | see `../leptronator/docs/PROVENANCE.md` |

Not in this repository, but statically linked into binary builds, whose
notices must accompany any binary distribution:

| Component | Licence text |
|---|---|
| LLVM libc++ / libc++abi 18 (clang-r510928 prebuilt) | `LLVM-Apache-2.0-WITH-LLVM-exception.txt` |
| zlib (AOSP `external/zlib`) | `zlib.txt` |
| AOSP `system/libbase`, `system/libziparchive` | Apache-2.0, `../LICENSE` |
| GoogleTest / GoogleMock (host test binaries only, never distributed) | `googletest-BSD-3-Clause.txt` |

Sources of the texts:
- LLVM: the toolchain prebuilt's NOTICE (`prebuilts/clang/host/linux-x86/clang-r510928/NOTICE`, first section).
- MapLibre Native: `LICENSE.md` at github.com/maplibre/maplibre-native,
  `main` revision `124f4214f6e2dcf849f7831cbe58e361650e8a35`.
- Arm optimized-routines, zlib and GoogleTest: the `LICENSE` files in the
  AOSP `android-14.0.0_r75` tree.
- bionic: the header of `bionic/libc/bionic/strtol.cpp` in the same tree.
