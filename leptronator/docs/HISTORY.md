# History record: authorship correction of 2026-12-03

On 2026-12-03 the commits made during our own development of this
repository (the commits after Digitalis
`246557a31ba5ba055b897d377fb8ced8afbcb5be`, including our cherry-picks of the
Teto patches) were re-recorded with the project maintainer identity
`pjohno <pjohno@proton.me>` in place of the development identity
`Claude Development <claude-dev@users.noreply.invalid>`. The maintainer
approved this one-time correction explicitly.

## What changed and what did not

- Only author and committer lines that named the development identity changed.
  Author and commit dates, time zones, commit messages and every file tree are
  byte-for-byte identical; each new commit has exactly the tree of the old one.
- Third-party authorship is unchanged. Upstream history is untouched, and
  cherry-picked commits keep their original authors (for example Doctor Logix
  for the Teto patches); only their committer, previously the development
  identity, now names the maintainer. Their `(cherry picked from commit …)`
  lines are kept as written, so they may name pre-correction hashes listed below.
- None of the affected commits was signed, so no signature was invalidated.

## AI-assisted development

All commits listed below that were authored by the development identity
were developed by the maintainer with AI assistance
(Anthropic's Claude). Most carry a `Co-Authored-By: Claude …` trailer.
Messages were preserved unchanged, so the following commits do not carry
the trailer although they were AI-assisted in the same way:

- `7664f2f22f2eafe48b0e1564121aef12425001d9` Retain Teto notices for the consolidated alpha

## Original revisions remain available

Existing Lepton and Leptronator bundles record the pre-correction hashes in
their provenance files. Those commits remain fetchable through these annotated
tags:

- `archive/pre-authorship-2026-12-03/feature/a14-registernatives` → `574732448d68f72648af3fa7c36480d458fb9d5e`
- `archive/pre-authorship-2026-12-03/feature/cpu-feature-model` → `42ae9f8ad928452ed7a15d838e41afdfbe7c8fb5`
- `archive/pre-authorship-2026-12-03/feature/crash-diagnostics` → `2dea1d79a561ce2ebf42cca643282d83838686a7`
- `archive/pre-authorship-2026-12-03/feature/go-runtime` → `430bc019de119669d326adb9576a9f95f92ec885`
- `archive/pre-authorship-2026-12-03/feature/phase3a-host-tests` → `8fa78a33b0e6fa4281b3407dd2a0a2877d9829c1`
- `archive/pre-authorship-2026-12-03/feature/teto-brk-ptrace` → `00788243cdf1baf9546d76e4cbdcc26c0e891951`
- `archive/pre-authorship-2026-12-03/feature/teto-fpcr` → `42154b9909f2eb0f02c576a626a9a1a477210249`
- `archive/pre-authorship-2026-12-03/feature/teto-mmap-noreserve` → `6492669ec6c1efdc018749cec68595ffdaef3223`
- `archive/pre-authorship-2026-12-03/feature/v0.1.0-alpha.1` → `270a05a70fe90eeb5b8ff251a5267d8c6fac9cc1`
- `archive/pre-authorship-2026-12-03/main` → `270a05a70fe90eeb5b8ff251a5267d8c6fac9cc1`

## Commit mapping

| Original commit | Corrected commit | Identity lines changed | Author | Subject |
| --- | --- | --- | --- | --- |
| `1368a671de4696b6307c3f83e3d2f227cfffaf5b` | `15583fcc2b0668826668975d7e5dda34679793e5` | author, committer | pjohno | android14: drop the berberis_all aggregation modules |
| `18cb3c4d980003379ef55990a14c8a729848c9b4` | `dfbccb6c3708a57368823792e6ebc163924f277c` | author, committer | pjohno | android14: build the emulated libvulkan API checker for the target only |
| `2b83899827076a56e40ce97a33e92be017a672c4` | `539f4ae5051766e7f5178695205269147378dc03` | author, committer | pjohno | device_arch_info: avoid nested same-quote f-string (Python < 3.12) |
| `71bae785495bebf9c2e1526dfdc61e53a4c79b69` | `9a2c08416a4dd98e515c17546710f1acd799782e` | author, committer | pjohno | leptronator: add translator-private libc++ 18 Soong modules (Route A) |
| `56e8c0a350b4adadb4a7b152ac95842a83da55c7` | `d18da911ca567d955c59a2d16ad99274bf8f36d6` | author, committer | pjohno | android14: link the device host side against private static libc++ 18 |
| `4cd6e6a63547a5584da8c087a62c631261fa8dd6` | `899e3994a8e937079638c9f5fa7680d890a0866d` | author, committer | pjohno | leptronator/tools: payload C++ ABI, ELF dependency and Soong reference audits |
| `3c49ae9add97621b3af175412b71888ffc9a2ddf` | `693726d54ed014b477f585aabfbd2124a85a66b5` | author, committer | pjohno | leptronator: README, LICENSE, NOTICE, build guide, provenance and CLAUDE.md |
| `42d6122478bf19d36718139cfb50cf0c44e45cee` | `40b6866eb7bb54bf7d08dbaddd2c30100e755308` | author, committer | pjohno | docs: collective attribution, source-first principles, test-material review |
| `5cc2c8c0826a7b354869ded2a2de1d3dada453b1` | `29566400360690959993d8a7609aa98d60717899` | author, committer | pjohno | android14: build berberis_arm64_host_tests for the 64-bit host only |
| `9190f8d9392f436c76449e9cf09f442537ed9c9a` | `946a7b9ebeb33b80352cab25b0657e833fa241ff` | author, committer | pjohno | android14: alias SYS_memfd_create for the glibc 2.17 host sysroot |
| `ffd94eac2a35345a52972e020606e20a2c65a3c7` | `377db3978180f46dd215dbef31178fa7fa51806f` | author, committer | pjohno | android14: Route A for the ARM64 host test suite (single libc++ 18) |
| `8fa78a33b0e6fa4281b3407dd2a0a2877d9829c1` | `a938219ea7e9b6735f127f537901a4677b50d1ec` | author, committer | pjohno | leptronator/tools: run-host-tests.sh; document the host regression suite |
| `c4b9dc604357385432c95b1f53e3547bb8323248` | `780bd64b6ed00c5ba14d53b310c65b3f70400546` | author, committer | pjohno | Add Apache-2.0 §4(b) modification notices to modified upstream files |
| `d7a083af248eef814c229e02e6f9b23628a23ffd` | `0831932a2abce9464c343b02a59f2198897fdd71` | author, committer | pjohno | LICENSES: full third-party licence texts; publication-readiness review |
| `55493ddc78ea20d9a09e6d9cee9375cc11e4e144` | `26b49813809f3b6e0e1469d8e627a6a647a034b8` | author, committer | pjohno | kernel_api/tools: record Digitalis's custom close_range/dup3 in custom_syscalls.json |
| `bd51a4064d64d4673dbd79d5fdec2a723cef9331` | `365d169432c796457ba4990054aa2f0ee593acb6` | author, committer | pjohno | arm64: single guest CPU model for HWCAPs, cpuinfo and ID registers |
| `fbbef06d286a867cba142b97151a08887b3f0c01` | `dd1d425e5046f600dd3693cc7be35df57a3987cb` | author, committer | pjohno | kernel_api: guest /proc/self/auxv, dirfd-aware procfs views, openat2 |
| `42ae9f8ad928452ed7a15d838e41afdfbe7c8fb5` | `d4d7d0f97f917571575213085ae0b68122d0b9c8` | author, committer | pjohno | leptronator/cpuinfo: generate /system/etc/cpuinfo.arm64.txt from the CPU model |
| `d7a5d751da331fe65f3b8ab3635a666c6b3a25fe` | `18efeec8a7a2cc552dae496c09716bd4be729e17` | author, committer | pjohno | README: GLES rendering and CPU feature reporting status |
| `e1274b10da00938e67a2900c8b587fcbcc7e4ee4` | `06e6c394768c68a10b7f543c36eb461570af6ede` | author, committer | pjohno | guest_os_primitives: log why a process is terminated for a misaligned guest handler |
| `430bc019de119669d326adb9576a9f95f92ec885` | `1679493ec1c8206fb427b51f4aa42b68d40802db` | author, committer | pjohno | guest_loader/arm64: keep AT_RANDOM's bytes on the guest stack |
| `2dea1d79a561ce2ebf42cca643282d83838686a7` | `2aba69ba70b419d447d9e518b12dabcda276ffc2` | author, committer | pjohno | crash_reporter: log a host backtrace for fatal signals |
| `574732448d68f72648af3fa7c36480d458fb9d5e` | `6d99a43e087ae23074addc782d554d8b581200cf` | author, committer | pjohno | jni (Android 14): wrap guest fnPtrs passed to RegisterNatives |
| `6492669ec6c1efdc018749cec68595ffdaef3223` | `f5b9a1a3adc177ff3263ee04490b52891ed6512d` | committer | Doctor Logix | Preserve Android memory reservations on container hosts |
| `00788243cdf1baf9546d76e4cbdcc26c0e891951` | `d1be32869b16e4a172abd59dae4b9f982955c2ae` | committer | Doctor Logix | Support ARM64 breakpoint siginfo and materialized ptrace regsets |
| `42154b9909f2eb0f02c576a626a9a1a477210249` | `3da3722943bd5dafe83a076410168797e8172823` | committer | Doctor Logix | Honor ARM64 FPCR rounding across interpreter and JIT tiers |
| `a280533b4af75ef8f03cf1c5298c7ea8c56c377f` | `0eef33cdb54ec0d3eaeda0f6e5544779691f6ab1` | committer | Doctor Logix | Preserve Android memory reservations on container hosts |
| `761a2425adda1a4bd208b4d4dc48c8e94410a5f9` | `325e0ade340a5e9e0ec57d9a2739e243bc88c356` | committer | Doctor Logix | Honor ARM64 FPCR rounding across interpreter and JIT tiers |
| `10477541e6024c960e154c6cc2b285ad208cc584` | `c8621fb010dd8007e4eb2c67c4619d53b525ffdb` | committer | Doctor Logix | Support ARM64 breakpoint siginfo and materialized ptrace regsets |
| `270a05a70fe90eeb5b8ff251a5267d8c6fac9cc1` | `7664f2f22f2eafe48b0e1564121aef12425001d9` | author, committer | pjohno | Retain Teto notices for the consolidated alpha |
