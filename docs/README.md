# App Shell documentation

[The project README](../README.md) is the maintained starting point for cloning,
previewing, editing identity, building and installing this starter. The
[App Guide](https://prophet60191.github.io/m5stack-cardputer-zero-app-guide/)
owns the general development and troubleshooting instructions.

| Topic | Read |
|---|---|
| Project instructions and session history | [AGENTS](../AGENTS.md), [CHANGELOG](../CHANGELOG.md) |
| System keys, official source decisions and installed evidence | [Keyboard audit](keyboard-audit-20261127.md) |
| Package identity | [Identity configuration](../app-identity.cmake) |
| Menu/layout starting point | [Starter layout](../src/app/starter_ui_layout.h) |
| Reusable selection styling | [Row focus style](../src/shared/row_focus_style.h) |

The keyboard audit records installed 0.1.1 and separates desktop/container tests,
real-device synthetic replay and physical presses. This starter has no radio,
camera, GPS or service dependency. Tests do not certify unrelated hardware.

Root source/configuration files retain the official Template/CMake layout.
build/, dist/ and package staging are generated outputs; do not move or delete
them as a side effect of organizing documentation.
