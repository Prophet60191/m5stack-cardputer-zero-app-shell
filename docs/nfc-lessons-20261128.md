# Applying the NFC lessons to App Shell — 2026-11-28

## Scope and foundation

Local follow-up to [the earlier improvement checks](improvements-20261128.md),
using the App Guide's development workflow. Existing dirty preview-isolation,
retry, checkpoint and row-reuse work was preserved. Baseline diff and hashes are
saved privately under ignored `build/nfc-lessons-20261128/`.

No LockOn/device access, hardware operation, commit, push, mirror synchronization
or publication occurred. The source identity remains 0.1.1; the development-only
Debian revision `rev2~local20261128` distinguishes the container candidate from
the installed-baseline package. This is not a new release. Choose a release
version and qualify the exact package separately before distribution.

Retain the official Template at `477fa6d217b683e3084c361a757f03dc8ca9f753`,
pinned LVGL at `85aa60d18b3d5e5588d7b247abf90198f07c8a63`, the official input/
display lifecycle and the Shell's existing three/four-row reuse. Adopt native
label behavior and focused persistence improvements; do not copy NFC's all-row
renderer, batch size, helper process or hardware architecture.

## Changes

- `ScrollList` keeps title, value and helper/error lanes single-line. Selected
  overflow uses native `LV_LABEL_LONG_SCROLL`; inactive text uses ellipses.
  Newlines/tabs are flattened in a display copy; stored/editor values remain
  complete. Text/mode caching avoids restarting unchanged animations. Native
  mode changes and object lifetime clean up inactive/destroyed animations.
- Existing row sizes, stripe, chevrons, overflow-only marker, selection/wrap,
  right-aligned values, fixed header/footer, Help and editor/action ownership
  remain. A visible gutter separates simultaneously scrolling setting names and
  values. Long reading/detail pages retain their useful multiline text.
- `page_shell.h` contains new row state, so it remains outside the live-preview
  file set. Close/reopen a watch preview to apply structural/shared-header edits;
  do not hot-swap an incompatible object layout into a running host.
- POSIX saves read a bounded regular file through the opened descriptor, reject
  symlinks/FIFOs/directories, preserve other configuration entries and comments,
  and replace through an exclusive same-directory 0600 temporary file. Short
  writes/EINTR, sync, checked close, rename and directory sync are handled. Bare
  relative filenames use the current directory. Temporary files are removed
  on failure. Bounded retry still acknowledges only successful persistence.
- A pre-rename failure preserves the previous file. A directory-sync failure
  after rename can leave the new file visible with uncertain durability; no
  universal rollback/crash-proof claim is made. Atomic replacement does not
  serialize multiple read/modify/write writers; this remains a single-owner
  settings flow.
- Windows retains a separate native CreateFile/WriteFile/FlushFileBuffers/
  MoveFileEx replacement branch. Its runtime and ACL behavior were not tested.
  Relevant primary API references are [CreateFileW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew),
  [FlushFileBuffers](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)
  and [MoveFileExW](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw).

## Rendering exposed a pinned dependency defect

Adding a real XRGB8888 display buffer to the headless page test triggered UBSan
in LVGL's NEON RGB888 renderer: two signed `(0xFF << 24)` expressions overflow
`int`. `cmake/lvgl-neon-alpha.cmake` verifies the original file's SHA-256
`2474db675a391795172ae856a3649062f894c9f72dfb3428d3732c8baec74c6d`,
creates a build-local copy replacing those two literals with `0xFFu`, and builds
that copy instead. The original source/license is preserved and the shared cache
is unchanged. NEON and sanitizer checks remain enabled. A changed source hash
fails configuration for review; this is a local correction, not an upstream fix.

Expanding redraw checks through selection exposed a second native integration
hazard in the Mac four-worker renderer: DOT processing can shorten a label buffer
while a queued draw task still walks its earlier line range. Diagnostic
instrumentation observed a NUL before the recorded line end; the glyph decoder
made no progress and the worker stalled. A sampled stack and failing render log
are retained privately. Reordering the label setters did not fix it.

Page labels now use LVGL's public draw-task event to supply an immutable
`lv_strdup` text snapshot, marked `text_local` so LVGL releases it with the task.
No shared source edit or rendering-thread reduction is needed. A failed snapshot
allocation skips that text draw. Tests assert task-owned text and actually redraw
after focus changes, wrapping and error selection; a 20-second CTest timeout
bounds any future stall. This preserves the small row window; it does not add
a general text renderer. The diagnostic native-source instrumentation was removed.

## Completed checks

- Regression tests first failed on the old selected-text/save behavior. The
  completed macOS Debug ASan/UBSan build passes **8 CTest groups**, including
  **8 watcher cases**. Leak detection is disabled (`ASAN_OPTIONS=detect_leaks=0`);
  animation teardown is asserted directly, not described as a leak check.
- Offline Debian 13 arm64 Release passes **7 CTest groups**, including synthetic
  evdev and system-key regressions. These are Linux process/input-path checks,
  not physical keyboard or framebuffer acceptance.
- Native label tests cover both themes, explanation/settings rows, long title/
  value/helper/error strings, X movement without Y movement, unchanged animation
  position on repeated selection, inactive animation removal, row reuse/wrap and
  deletion cleanup. Synthetic production-widget renders cover top/middle/end and
  an error row in both themes; fixed chrome and lane geometry were inspected.
- Preferences tests inject a real partial-file write failure via a child-only
  file-size limit, verify previous bytes survive and retry succeeds, preserve
  unrelated sections/comments, check 0600 modes, relative paths, temporary-file
  cleanup, oversize rejection and POSIX symlink/directory/FIFO refusal.
- The actual development installer passes fresh install, upgrade from the known
  0.1.1-rev1 baseline, reinstall and purge in an offline disposable Debian image
  containing its declared runtime prerequisites. A normal-user probe uses the
  real preference implementation to save and reload; complete seeded preferences,
  including unrelated settings, survive every package transition. `dpkg --audit`
  is empty. Test executables and system services are not installed. No GUI was
  launched as root or used as an unsupported version probe.
- The first install-test image lacked declared `libglib2.0-bin`; installation
  correctly refused configuration. The prepared matching image supplies it.
  The normal-user probe needed an executable temp mount/mode in the harness.
  Neither setup issue required changing dependencies, bypassing dpkg checks or
  touching a device. This is not a minimal/fresh-device dependency qualification.
- Local Markdown targets/anchors and whitespace checks pass. Logs, scripts,
  synthetic renders, artifact hashes and the compared source snapshot live under
  ignored `build/nfc-lessons-20261128/`; they are not published evidence assets.

Host verification command after building:

```sh
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/improvements-20261128 --output-on-failure
```

The companion guide records the general text preference, whole-task measurement,
native-layout trap, strict import/numeric/buffer validation, optional helper
cleanup and source/archive checks. App-specific results remain here.

## Deferred acceptance

No interactive SDL walkthrough or device acceptance is claimed by these headless
checks. When coordinated device access is available, choose the release identity,
rebuild/inspect the exact installer and check ordinary-user launch/exit/reopen,
appearance persistence, real display and physical keyboard behavior. Windows
remains unqualified. Source publication and exact-commit CI require a later
explicitly authorized release step. Keep the known installed artifact and other
apps, data and ADB state intact.
