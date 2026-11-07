<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# DirectWrite family and metrics diagnostic

`win-dwrite-font.c` loads the installed Wine DirectWrite implementation through
its public COM interfaces. It inspects system collection membership for Arial,
Times New Roman, Courier New, Segoe UI, Tahoma and Liberation Sans. For each
present family it creates a normal face and checks design units, ascent/descent,
character-to-glyph mapping and positive advances for `H` and the space glyph.
Space does not need a visible glyph outline.

The separate GDI interop lookup reports how LOGFONT requests resolve, including
requests for absent families. It does not assume those lookups succeed or that
Chromium uses the same fallback path. The required reference family is Wine's
bundled Tahoma; absent optional families are diagnostic observations. PASS needs
valid Tahoma metrics and no failed metrics checks for present/matched faces.
Require the printed result and exit0. This does not qualify Chromium selection,
its font-service IPC, rendering or Battle.net login.

Build with the pinned PE32 compiler:

```sh
i686-w64-mingw32-clang -std=gnu11 -Wall -Wextra -Werror -O2 -static \
  tests/linux/win-dwrite-font.c -ldwrite -o dwrite-font.exe
```

Preflight imports with `tools/pe-deps.py` against the actual staged Wine DLLs and
API-set schema. Transfer the PE with WineDev, submit it through the persistent
Windows probe runner and retain its stdout and exit status. Keep the owned
session's outer deadline; font collection initialization is part of the test.
