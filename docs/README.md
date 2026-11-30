# App Shell documentation

[The project README](../README.md) is the maintained starting point for cloning,
previewing, editing identity, building and installing this starter. The
[App Guide](https://prophet60191.github.io/m5stack-cardputer-zero-app-guide/)
owns the general development and troubleshooting instructions.

| Topic | Read |
|---|---|
| Project instructions and session history | [AGENTS](../AGENTS.md), [CHANGELOG](../CHANGELOG.md) |
| System keys, official source decisions and installed evidence | [Keyboard audit](keyboard-audit-20261127.md) |
| Installed 0.1.2 and passed owner acceptance | [Installation record](install-20261128.md) |
| Local preview/persistence improvements and pending acceptance | [2026-11-28 checks](improvements-20261128.md) |
| Selected-row horizontal text, atomic settings and local package checks | [NFC lessons follow-up](nfc-lessons-20261128.md) |
| Reusable development and improvement process | [App Guide workflow](https://github.com/Prophet60191/m5stack-cardputer-zero-app-guide/blob/main/docs/development-workflow.md) |
| Package identity | [Identity configuration](../app-identity.cmake) |
| Menu/layout starting point | [Starter layout](../src/app/starter_ui_layout.h) |
| Reusable selection styling | [Row focus style](../src/shared/row_focus_style.h) |

The keyboard audit records installed 0.1.1 and separates desktop/container tests,
real-device synthetic replay and physical presses. This starter has no radio,
camera, GPS or service dependency. Tests do not certify unrelated hardware.

Root source/configuration files retain the official Template/CMake layout.
build/, dist/ and package staging are generated outputs; do not move or delete
them as a side effect of organizing documentation.
