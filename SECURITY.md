# Security policy

This policy covers Leptronator and its companion repository
[platform_frameworks_libs_native_bridge_support](https://github.com/pjohno/platform_frameworks_libs_native_bridge_support).

## Scope

Leptronator runs untrusted ARM64 app code inside an Android app process.
It is not a security boundary: Android's normal app sandbox applies to the
translated process, and the translator shares that process. Relevant
reports include, for example:
- a guest app gaining capabilities the same app would not have when run
  natively, through the translator, its syscall emulation or its proxies;
- memory corruption in the translator, JIT or proxies that guest input can
  trigger;
- a build or payload issue that would place unexpected files or
  permissions into a system image.

Crashes and incorrect results that need no attacker are ordinary bugs.
Please report them in the public issue tracker.

## Supported versions

Only the current `main` branch, and the revision pinned by the current
Lepton release, receive fixes. The project is experimental and has no
long-term support branches.

## Reporting a vulnerability

Please do not open a public issue for a vulnerability. Use GitHub's
private vulnerability reporting ("Report a vulnerability" on the
repository's Security tab). Include the revision, the host and Android
environment, and steps or a test case to reproduce it.

This is a small, independently maintained project. Reports are
acknowledged on a best-effort basis, and fixes go to `main` first. If a
problem also affects Digitalis or AOSP Berberis, please report it to them
as well, or tell us so that we can coordinate.
