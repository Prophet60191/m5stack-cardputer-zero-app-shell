# Cardputer Zero App Shell

Standalone native LVGL/Template teaching app. Read README.md, CHANGELOG.md and
docs/README.md and docs/keyboard-audit-20261127.md. The companion app guide owns build and design
instructions. Preserve official attribution, ordinary-user operation, focus and
editor ownership. Desktop tests do not prove physical keys. Avoid radio, camera,
GPS or other app changes. Keep ADB enabled when doing authorized device work.

Installed keyboard update is verified; read docs/keyboard-audit-20261127.md.
Keep physical-key acceptance separate from the completed real-device replay.

## Preview and rendering conventions

Watch previews isolate preferences per build; failed saves stay pending with
bounded retries. Keep selected-row native horizontal scrolling, inactive ellipses,
full stored/editor values and the existing three/four-row window. Shared row-state
edits require closing and reopening the preview. Preserve atomic private POSIX
saves, unrelated configuration entries and the selection/redraw timeout test.

Page labels use LVGL-owned text snapshots so native DOT processing cannot mutate
a queued parallel draw's buffer. Do not reduce render workers or suppress checks.
The hash-checked LVGL NEON alpha correction is build-local; never edit the shared
dependency cache. Prior isolation/checkpoint evidence is in
[the earlier report](docs/improvements-20261128.md).

## Current state

App Shell 0.1.2-rev1 is installed on Lockon; read
[the installation record](docs/install-20261128.md). All 21 packaged regular files,
four checked settings files, libraries and package health verify. Both ADB services
and launcher remain active. The owner passed physical Start/About/list scrolling, keyboard/Esc, and
appearance persistence across close/reopen on 2026-11-28. No radio/hardware operation was performed.

The owner authorized source commits and GitHub synchronization on 2026-11-30. Preserve earlier improvement/NFC work and
private rollback evidence. The earlier offline limits remain in
[the NFC-lessons report](docs/nfc-lessons-20261128.md). Later documentation edits
do not imply a new binary. No CI workflow is configured for this repository;
retain local validation separately. No public installer release or Store submission is implied.

## Publication privacy

Use the owner's GitHub handle `Prophet60191` and GitHub no-reply address for
owner attribution and package/commit contact. Do not publish the owner's legal
name or personal email in source, licenses, documentation, PDFs, archives,
installer metadata or Git authorship. Preserve other contributors' attribution.
