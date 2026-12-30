# Leptronator: development instructions

Leptronator is the ARM64-to-x86_64 Android translator: Digitalis
(`android16`), which is AOSP Berberis plus an ARM64 frontend, adapted to
build in an Android 14 tree. Read README.md, then BUILDING.md, DESIGN.md,
COMPATIBILITY.md and PROVENANCE.md in leptronator/docs/ first.

## Engineering principles (source first)

The goal is a fully maintainable, source-built Android ARM64-to-x86_64
translator, not a collection of compatibility patches applied to
precompiled binaries. Where a choice exists:

- Rebuild components from source rather than modifying binaries.
- Make proper source-level backports rather than runtime workarounds.
- Rebuild incompatible dependencies rather than masking ABI
  incompatibilities.
- Implement missing functionality correctly rather than stubbing it.
- Correct the underlying translator behaviour rather than patching
  application binaries.
- Report capabilities accurately rather than advertising unsupported
  functionality.
- Fix the actual problem rather than disabling the check that detects it.

A source-level compatibility abstraction is acceptable when it is a
correct, maintainable answer to a genuine platform difference. A temporary
runtime shim needs a specific technical justification, documented
limitations, and a plan for a permanent source-level solution. Binary
patching, silent no-ops, false-success returns and disabled correctness
checks must never become part of the maintained implementation.

The long-term aim is control over the translator, guest libraries, proxy
implementations, JIT compilation, CPU feature reporting and runtime
behaviour, so that compatibility and performance problems can be
investigated and corrected directly.
- Keep the divergence from Digitalis and AOSP Berberis manageable.
- Correctness, security and reproducibility come before short-term
  compatibility gains.
- Optimise only on the basis of measured performance, with regression
  tests.

## What belongs here

- The translation engine: decoder, interpreter, lite translator, heavy
  optimiser, JIT and code generation.
- Guest CPU state, ARM64 feature and timer registers, FPCR/FPSR,
  syscalls, signals, memory and address-space reservations.
- JNI and native-bridge runtime behaviour, and the translator-side proxy
  implementations (`android_api/`).
- Android 14 build adaptations, Route A static libc++ 18
  (`leptronator/cxx18/`, `leptronator_hide_cxx_runtime.map`).
- Instruction correctness tests, and payload audit tooling that is
  independent of any product (`leptronator/tools/`).

It does not belong here:
- Guest bionic, guest linker and proxy *generation*: these go in the
  companion `platform_frameworks_libs_native_bridge_support` repository.
- Lepton's product configuration, payload injection, images, bundles,
  launcher and end-to-end app tests: these stay in Lepton
  (`pjohno/lepton-x86_64`). Nothing here may depend on Lepton's device
  tree.

## Branches and remotes

- `main` is the maintained Android 14 implementation. Every commit on
  `main` must build and pass the audits.
- Make changes on feature branches (`feature/<topic>`), then merge to
  `main` once they are verified.
- `upstream` is Digitalis (`android16` only). `aosp` is AOSP Berberis.
  `teto` is a reference fork. All three are fetch-only: their push URLs are
  disabled. Never push to them.
- Never force-push, rewrite published history, push tags in bulk, or
  delete remote branches without approval.

## Upstream tracking

- Keep close to Digitalis. Avoid cosmetic changes and renames:
  `libberberis_*`, `berberis::` and the file layout stay as they are.
- To integrate a Digitalis update:
  1. Fetch `upstream`, then review `git log main..upstream/android16`.
  2. Merge it on a branch, and resolve conflicts with the Android 14
     commits by understanding them, not mechanically.
  3. Rebuild, then run `bp_refs.py` for new Soong references Android 14
     lacks.
  4. Run the C++ ABI and ELF audits, then the correctness and runtime
     tests.
  5. Only then merge to `main`. Lepton updates its source lock separately.
- Adopt Teto changes one at a time, as individual commits that keep Teto's
  authorship and Apache-2.0 attribution, each with a regression test. Keep
  Digitalis's JIT reservation semantics. Do not import changes Digitalis
  already has.
- Note changes that could go back to Digitalis, but do not open upstream
  pull requests or contact maintainers without the owner's approval.

## Provenance and licensing

- Keep every existing copyright notice and all upstream authorship. Never
  rewrite or squash upstream commits.
- New translator files: `SPDX-License-Identifier: Apache-2.0`. Attribute
  our work collectively to "The Leptronator contributors" where an
  attribution is needed (NOTICE, docs), but do not write copyright-holder
  lines for it, and never change upstream notices. The audit scripts in
  `leptronator/tools/` keep their MIT licence. Keep NOTICE's list of
  separately licensed components current.
- Test data:
  - Commit only redistributable test data. Prefer independently generated
    ARM64 instruction sequences for permanent regression tests.
  - Material that cannot be redistributed stays outside the checkout (in the
    local experiment workspace). Tests read it only through an explicit
    opt-in path or variable, and skip cleanly without it.
  - Normal builds and CI never need it.
- When merging upstream, review new test data and any new code described
  as captured, verbatim or harvested, then classify it in PROVENANCE.md
  before merging.
- Prism is reference-only. Never copy its code, patches, scripts or
  binaries, and never copy Google's proprietary NDK translator.
- Do not publish binaries or payloads, and do not change repository
  visibility. The owner decides both.

## Build environment

- Build in an Android 14 (`android-14.0.0_r75`) tree with this repository
  at `frameworks/libs/binary_translation` and the companion repository at
  `frameworks/libs/native_bridge_support`. The required revisions and
  targets are in BUILDING.md.
- Commit first, then let the build tree fetch the exact commit. Do not
  develop directly in a build tree's copy. If a fix is made there, export
  it (`git diff`/`format-patch`) and commit it here, so the two cannot
  silently diverge.
- Do not run git maintenance (gc, repack, prune) in build trees whose
  objects may be shared with other checkouts.

## Testing requirements

- **Host suite.** `berberis_arm64_host_tests` is the Digitalis ARM64 host
  suite: decoder, interpreter, lite and heavy tiers, differential fuzzers,
  tier coverage and kernel API. It must pass in full.
  - Build: `m berberis_arm64_host_tests`.
  - Run:
    `out/host/linux-x86/testcases/berberis_arm64_host_tests/x86_64/berberis_arm64_host_tests`.
  - It uses Route A on the host too, so it must not link the platform's
    libc++ 8-built gtest, gmock or libbase.

- Every payload: `cxx_abi_audit.py` PASS, and `elfdeps.py` with only the
  known, explained entries.
- Translator changes: a regression or correctness test where practical.
  Report correctness and performance separately.
- Runtime claims need evidence (logcat, maps, results). Do not claim
  graphics, game compatibility or performance from the JNI smoke test.

## Commits

- One logical change per commit. Use a subject prefixed by area (for
  example `android14:`, `leptronator:`, `backend:`), then a body that says
  why and how it was verified.
- Author: the repository-local identity. End the message with any
  co-author trailer required by the session.
- Never commit build outputs, payloads, images, APKs, credentials, logs
  with personal data, or machine-specific configuration.
