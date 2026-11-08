<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Windows multimedia timer diagnostic

`win-mm-timer.c` exercises WinMM without Qt or Chromium. It queries timer
capabilities, requests1ms resolution and starts a16ms periodic function
callback with synchronous cancellation. The callback signals an event after
five invocations. The main thread waits at most5seconds, cancels the timer,
restores resolution, closes the event and reports every API result.

```sh
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror \
  tests/linux/win-mm-timer.c -lwinmm -o mm-timer-x86.exe
aarch64-w64-mingw32-clang -O2 -Wall -Wextra -Werror \
  tests/linux/win-mm-timer.c -lwinmm -o mm-timer-arm64.exe
```

Run each PE in the selected bounded Wine session. Require `MM_TIMER` with
`PASS`, at least five callbacks and exit0. The reported elapsed time includes
synchronous cancellation and is observational; it is not a precision or
latency qualification. Callback delivery does not establish Qt posted-event
dispatch or browser message-pump operation.
