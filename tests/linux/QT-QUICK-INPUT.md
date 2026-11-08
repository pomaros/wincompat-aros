<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Installed Qt Quick diagnostic

`qt-quick-input.qml` draws a local window, a text field and a Check button.
Run it with the installed Battle.net Qt5.15.1 DLLs and QML plugins to separate
Qt rendering/input from the client's Agent, catalog and CEF startup.
It reads no account data. Its10minute timer closes the diagnostic.

The optional runner is the unmodified MSVC2019x86 `qml.exe` from the official
[Qt5.15.1 SDK repository](https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt5_5151/Updates.xml).
The qtdeclarative archive version is `5.15.1-0-202009071110`, filename
`qtdeclarative-Windows-Windows_10-MSVC2019-Windows-Windows_10-X86.7z`, SHA256
`8f8174296cb10517f201e191c85d95c2902cb2e5c9ddd536ed291506d88338ec`.
Extract `5.15.1/msvc2019/bin/qml.exe`; its SHA256 is
`d5113a32e8e8d330139be3193518c3a81d16c0d8d79bb82e117994f4e540d461`.
This Qt tool is GPLv3 with Qt exceptions, not project-originated MIT code;
retain Qt's notices and its corresponding
[tool source](https://github.com/qt/qtdeclarative/tree/v5.15.1/tools/qml).
Do not stage the SDK's DLLs over the installed application.

Place the tool beside the installed Qt DLLs as `qml-probe.exe`, and this fixture
at `C:\cef-probe\qt-quick-input.qml`. Preflight the executable's module imports
with the staged Wine API-set schema, and compare its Qt function imports against
the actual installed exports. Bind the checked DLL hashes to the guest copies.
A matching Qt version string alone does not establish compatible feature builds.

Build `win-qt-quick-launcher.c` as PE32 with the pinned llvm-mingw compiler:

```sh
i686-w64-mingw32-clang -std=gnu11 -Wall -Wextra -Werror -O2 -static \
  tests/linux/win-qt-quick-launcher.c -o qt-launcher.exe
```

The installed vendor QML directories contain plugin DLLs without standalone
`qmldir` metadata. This does not establish a broken application installation:
the application can supply metadata in resources. For this standalone tool,
copy this fixture's `qt-imports` directory to `C:\cef-probe\qt-imports` and
copy the installed `qtquick2plugin.dll` into `QtQuick.2`, and the installed
`windowplugin.dll` into `QtQuick/Window.2`. Create and verify nested directories
before transferring files. Use the application's plugins, not SDK replacements.

Stage the launcher at `C:\cef-probe\qt-launcher.exe` and submit it through the
persistent Windows runner. It sets the Windows environment before CreateProcess,
then launches the tool with `-I C:/cef-probe/qt-imports`. Its child wait is bounded
at12minutes; retain the outer Wine/VM bounds as CreateProcess itself can block.

Wine11 filters raw Unix `QT_*` variables when building the Windows environment
(`dlls/ntdll/unix/env.c`). Setting Unix `QT_QUICK_BACKEND=software` alone does
not select the backend for the Windows application. This launcher explicitly
sets `QT_QUICK_BACKEND=software`, `QT_FORCE_STDERR_LOGGING=1`, QSG_INFO and plugin
diagnostics through SetEnvironmentVariableA. Alternatively, Wine imports
`WINEQT_QUICK_BACKEND=software` as Windows `QT_QUICK_BACKEND=software`.
Require the `Loading backend software` diagnostic, not just the controller argv.

The tool's `--software` option requests software OpenGL, which is distinct from
the Qt Quick software adaptation; use the explicit environment setting above.
The native controller log receives plugin/backend diagnostics and QML markers.
Require the actual visible scene, real mouse focus, typed `aros`, Check input
and QT_PROBE_INPUT_OK. QT_PROBE_READY only proves QML object creation.
No form value is assigned by the fixture; keyboard input remains an independent
requirement. A Qt probe pass does not qualify CEF or Battle.net login.

Actual isolated api36s QEMU run (Build/w-qt-quick-probe2) displays the scene,
receives physical QMP keystrokes `aros`, shows `Input verified` after a mouse
click, emits QT_PROBE_INPUT_OK and exits0. Screenshots are
Build/w-linux-launch/qt-quick2-{created,typed,check-upper}.png.
A click at the visible button center did not activate it; a higher click inside
the button did. This pass covers working activation, not general coordinate
accuracy. Qt success does not establish CEF text input or Battle.net sign-in.

For periodic delivery diagnosis, stage `qt-periodic-timer.qml` under both
`C:\\cef-probe\\qt-periodic-timer.qml` and
`C:\\cef-probe\\qt-periodic-no-text.qml`. Launch with `--periodic` or
`--periodic-no-text`. The latter omits construction of the Text object.
For `--periodic-hidden`, stage the same source as `qt-periodic-hidden.qml`;
it omits Text construction and leaves the window hidden to compare animation
scheduling without an exposed surface. Both
collect five16ms callbacks, arrival times, binding costs and initial logging
cost; there is no per-callback console logging. Require QT_PERIODIC_PASS and
runner exit0, and retain the reported elapsed time separately from delivery.
The QML10second timeout shares the event loop being examined; the launcher’s
12minute wait and outer VM deadline provide independent bounds.

`win-qt-clock.c`, built as x86 with the same compiler flags and placed beside
the installed Qt5Core.dll, calls the pinned public QElapsedTimer exports. Its
two-qint64 storage follows the Qt5.15.1 public header. It compares elapsed
milliseconds/nanoseconds with QPC and GetTickCount64 around Sleep(1000), writes
`C:\\cef-probe\\qt-clock.txt`, and requires result0 plus runner exit0.
This tests clock progression separately from Qt event delivery.
