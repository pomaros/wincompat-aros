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

## Prefix font setup

The pinned Liberation Fonts archive in `sources.lock.json` supplies the regular,
bold, italic and bold italic faces for Sans, Serif and Mono. Verify its SHA256
before extracting it, retain its original LICENSE and keep the font bytes
unchanged. Deliver all twelve TTFs into the owned prefix's `C:\windows\Fonts`
and the license as `Liberation-LICENSE.txt`, through WineDev. Stop the browser
before configuration and use new processes to verify their font collections.

`win-font-setup.c` registers the staged files through AddFontResourceEx and the
native Fonts registry key. It maps Arial, Helvetica, Segoe UI and Microsoft Sans
Serif to Liberation Sans, Times New Roman to Liberation Serif, and Courier New
to Liberation Mono through Wine's `Fonts\Replacements` key. A differing
existing registry value is preserved and reported as failure. An identical
value is accepted without rewriting it. The helper does not remove files or
provide an uninstall mode.

```sh
i686-w64-mingw32-clang -std=gnu11 -Wall -Wextra -Werror -O2 -static \
  tests/linux/win-font-setup.c -lgdi32 -ladvapi32 -o font-setup.exe
```

Preflight imports, deliver this PE, and run it through the same owned probe
runner. Require all twelve resources to load, FONTSETUP PASS and exit0. Then run
the independent DirectWrite diagnostic in a new Windows process. The system
collection must expose the default aliases with valid metrics and GDI interop.
Finally retest the unchanged Chromium input gate; installing fonts alone does
not establish browser or Battle.net acceptance.
