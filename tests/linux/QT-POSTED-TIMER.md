<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Qt posted-event delivery under slow native message dispatch

`qt-posted-timer.c` constructs the installed MSVC Qt5.15.1 QCoreApplication
through its exported public functions. A precise single-shot timer requests
quit after five seconds. A thread-local WH_GETMESSAGE hook spends15ms handling
removed WM_TIMER messages, exceeding the10ms foreign-loop timer interval.
An independent thread bounds event-loop execution at120seconds.

```sh
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror \
  tests/linux/qt-posted-timer.c -o qt-posted-timer.exe
```

Place the identical PE beside each explicitly selected Qt5Core.dll and launch
with an output label, for example `qt-posted-timer.exe reference`. It writes
`C:\cef-probe\qt-precise-reference.txt`; the directory must exist. Keep the
application alive beyond DLL initialization; a60second launcher deadline can
expire before the event-loop guard produces a result.

The fixture binds to the vendor DLL accepted by the private qt-aros queue's
hash-checked diagnostic tool. It reports both loaded branch displacements,
so a cached or unintended DLL cannot silently establish the comparison.
It uses no replacement QObject vtable and no fabricated timer callback.

Require the original DLL's guard result124 with continued native message
removal, followed by result0 and Qt exit0 with the candidate. Archive each
output and runner exit independently. An early initialization phase, timeout
of the launcher, wrong DLL identity or missing artifact is incomplete.
Elapsed time includes first-window initialization and teardown; it is not a
timer precision benchmark. Battle.net painting/input and account login have
separate acceptance requirements.
