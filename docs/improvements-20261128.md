# Shell improvement checks — 2026-11-28

## Scope and status

Local uncommitted changes based on `d231625662f4da8f9644156e9b1ae3fa0e7d76d6`.
No device access, installation on Lockon, source-mirror synchronization, commit,
GitHub push or new release occurred. Existing installed 0.1.1 evidence remains
separate. Development package metadata is still 0.1.1; assign a new version and
rebuild before any later update is released. Retain the known installed package.

The [general development workflow](https://github.com/Prophet60191/m5stack-cardputer-zero-app-guide/blob/main/docs/development-workflow.md)
owns the reusable process; this record owns Shell-specific results. Both documents
are local preparations until the deferred publication phase.

## Changes

- Watch-mode previews set `XDG_CONFIG_HOME` and `XDG_RUNTIME_DIR` under each
  build's `.preview` directory, with private directory permissions. The parent
  environment is not modified. Separate build directories do not share theme
  preferences. Direct executable launches retain their documented normal-user
  preference path; no new backend or hardware service is added.
- Appearance persistence tracks the last successful save separately from the
  requested value. A failed write remains pending and retries once per second
  while pending, with a final attempt at exit. The first failure is logged without
  repeating that warning every tick; successful retry is logged. No write occurs
  for an unchanged successful value. Writes explicitly close/check the stream
  before reporting success. This does not introduce transactional/crash-proof
  settings storage or promise persistence when storage remains unavailable.
- New regression checks use the real preference helper and filesystem to cover
  a blocked parent, repeated failure, cancellation, recovery and unchanged values.
- Existing page tests now assert row objects are not deleted on selection/wrap.
  The actual simulator checkpoint writer is checked for no writes on unchanged
  state and a write on changed state. Watcher tests check per-build environment
  isolation and private directory permissions.
- The starter README/documentation map link the reusable workflow. The guide's
  App Shell chapter describes the preview settings boundary.

The existing row-reuse, overflow-only indicator, wrap, editor-state preservation,
keyboard/system actions and optional performance-overlay behavior are retained.
No Mesh supervisor, socket protocol, history database or GPS logic was copied.

## Completed validation

- Fresh macOS Debug build with AddressSanitizer/UndefinedBehaviorSanitizer:
  all **8 CTest suites pass**, including all **7 watcher test cases**.
  Command after configuration/build:
  `ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ctest --test-dir build/improvements-20261128 --output-on-failure`.
  Leak detection is disabled; no leak-check claim is made.
- Offline Debian 13 arm64 Release build: all **7 Linux CTest suites pass**,
  including the synthetic evdev-to-editor test and standalone system-key tests.
- The actual developmental `.deb` builds and installs in the disposable container;
  `dpkg --audit` is empty, the app executable exists and the new preference test
  helper is not installed. This is a container fresh install, not a fresh-device
  or upgrade/rollback qualification for this candidate.
- Local Markdown target checks and `git diff --check` pass.

The initial watcher assertion needed to resolve macOS `/var` versus `/private/var`
temporary-directory aliases. The first package-copy attempt hit the read-only
source mount; configuring `CPACK_OUTPUT_FILE_PREFIX=/work/dist` resolved the test
setup. Neither issue required weakening a product check or changing device state.

Local logs and source hashes are under ignored `build/improvements-20261128/`;
arm64 outputs/logs use `build/improvements-20261128-arm64*`. Do not redistribute
an uncommitted development package as an exact-source release.

## Remaining acceptance

When Lockon is available, coordinate the update, choose the release version,
rebuild and verify the exact artifact, preserve user preferences and other apps,
and check actual launch/exit/reopen, appearance persistence and physical keyboard
behavior. Prior input replay does not substitute for physical-key acceptance.
No new interactive simulator walkthrough or hardware acceptance is claimed in
this pass; actual headless LVGL interaction/state tests cover local UI behavior.
Then finalize documentation, commit/push when authorized and check exact-source
CI. No radio/Cap tests are required by this hardware-independent starter update.
