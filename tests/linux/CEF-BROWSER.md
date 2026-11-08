<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Installed CEF diagnostic

`cef-browser.c` is a PE32 application that loads the installed `libcef.dll`
through its C API. It uses the same CEF 108 library and resource directory as
Battle.net, without starting its Agent, catalog or Qt frontend.

External header inputs, fetched only into ignored Build directories:

- CEF branch5359, commit `a98cd4cdc0fdc49b6c38ba10cec800922745441e`,
  from https://github.com/chromiumembedded/cef.git. Retain its BSD license
  (`LICENSE.txt`) with any distribution of the compiled diagnostic.
- Chromium `net/base/net_error_list.h`, commit
  `5b477e094962242f87536cc5089044bd37c0f052` (108.0.5359.125), from
  https://github.com/chromium/chromium. Retain Chromium's BSD license.

The installed Blizzard build identifies itself as
`108.0.0-blizzard-5359.2806+7218955+chromium-108.0.5359.125`.
The fork's platform API fingerprint is
`d0ce589299a554603525cb9fd0abe907db55b65d`. The executable refuses other
fingerprints. Its global settings size check requires244 bytes (public
headers:240), and its window copier reads68 bytes (public headers:60).
The probe allocates the complete fork-sized buffers, populates only verified
common-prefix fields, and leaves all other settings zero/default. The browser
settings size matches176 bytes. No installed DLL is patched or size check bypassed.
Initialization and actual callbacks must still be observed on the guest.

Build from this repository, supplying absolute paths to pinned header trees:

```sh
python3 tools/build-cef-browser-probe.py \
  --cef-headers /ABS/cef-5359 \
  --chromium-headers /ABS/chromium-headers \
  --cc /ABS/llvm-mingw/bin/i686-w64-mingw32-clang \
  --out /ABS/NEW-BUILD
```

The Chromium header is supplied under `net/base/net_error_list.h`; the builder
verifies SHA256 `bcf802292c5df239891928aed23e495c5f1e25810b3fce7c02f23dfb42c9ddeb`.
Retain the notices in [cef-licenses](cef-licenses) beside any distributed binary.

Place `cef-browser.exe` beside the installed libcef and its resources. Place
`cef-browser.html` at `C:\cef-probe\local.html`. Run the PE with the maintained
LinuxHost/Wine prefix and a fresh one-use entropy seed. The default URL is the
local page; a positional first argument selects an HTTPS URL for a later test.
No certificate validation is disabled. The CEF callback explicitly adds
`disable-gpu` and `disable-gpu-compositing` in each process.

Optional inherited environment controls:

- `CEF_PROBE_RENDER=software-only` also disables the3D software rasterizer and
  GPU rasterization, and selects `use-gl=disabled`. This tests CPU2D composition
  without falling back to the Vulkan-based SwiftShader path. Actual painting
  must still be verified.
- `CEF_PROBE_IPC_TIMEOUT=120` extends the child connection deadline to120seconds.
  Accepts1–600seconds; omission retains Chromium's default. The pinned Chromium
  `content/child/child_thread_impl.cc` uses15seconds, then logs EnsureConnected
  and terminates that child with status0 if its internal channel is not connected.
  A longer deadline still requires a real connection; it does not simulate one.

Creation uses CEF's asynchronous API, allowing the main message loop to run while
the browser starts. The event log reports process type, render mode and any
deadline override for each child.

A vectored exception observer records breakpoint registers, nearby instruction
bytes, module/offset and a bounded frame-pointer walk. It always returns
EXCEPTION_CONTINUE_SEARCH and does not suppress or resume a failed renderer.

`C:\cef-probe\events.log` is opened and closed for each report, allowing live
retrieval through the development agent. It reports DLL/export failures,
initialization, browser creation, main-frame load/error and closure.
Set `CEF_PROBE_LOG_LABEL` to1–48 ASCII letters, digits, hyphens or underscores
to select `events-LABEL.log` for every inherited subprocess. Invalid labels exit8.
Use a fresh label for each iteration rather than replacing a log that a live
process may retain. Without a label the output is `events.log`.

`chromium.log` contains CEF's own diagnostics. Each instance defaults to
five minutes after initialization, plus thirty seconds for closure.
CEF_PROBE_RUN_SECONDS accepts30–1200seconds for a deliberately longer bounded
diagnostic. The explicit `--run-seconds=N` argument accepts the same range and
overrides the inherited environment. LOAD_LIBRARY/INITIALIZED timestamps separate startup phases;
WEBKIT_READY and JS_CONTEXT_READY report actual renderer callbacks. Initialization
and subprocess startup still require an outer bounded VM run.

`--scheduled-pump` replaces continuous CEF polling with its external-message-pump
callback. The callback posts work to a message-only Windows window, and requested
delays use Windows timers, capped at33ms. After work, a33ms fallback timer
keeps CEF progressing when it requests no further notification, following the
branch5359 external-pump example. CEF work is called only by those messages/timers;
the main wait checks the diagnostic deadline and navigation controls without
periodically calling CEF. PUMP_SCHEDULE_FIRST and PUMP_SUMMARY separate callback
registration, dispatched work, timer work, fallback scheduling and failures.
PUMP_PROGRESS retains counters during a stall. Initialization defers reentrant
work until cef_initialize returns. Require real content and
normal closure as well as nonzero callback/work counts. This isolates Windows
message-loop integration; it is not the application's Qt integration itself.
It can be combined with `--windowless` for a bounded local content/closure gate.

`--embedded` creates an ordinary top-level parent with an800×600 client area
and embeds CEF as a visible child window at client origin0,0. This separates
child-window parenting from the application’s Qt integration. It is incompatible
with `--windowless`. Require actual page paint and input, followed by normal
browser and parent closure; parent creation alone is not acceptance.

For the separate offscreen-rendering diagnostic, append `--windowless` to the
command line. CEF receives an800×600 view rectangle and delivers BGRA pixels
through its render handler. The probe requires at least1% of the pixels to match
the local fixture background (`#15283b`), saves the actual buffer as
`C:\cef-probe\osr.bmp`, then requests normal closure. This mode defaults to a page
bound of at most300seconds after initialization; an explicit `--run-seconds=N`
can extend it. Check the final load, paint, save and
closure fields and the runner exit code; inspect the saved bitmap. A paint
callback alone does not qualify browser input or Battle.net login. This mode
requires the maintained local fixture; it does not accept arbitrary HTTPS pages
as the background reference.

For the local page, verify its visible text, type `aros`, and click **Check
input**. A successful DOM handler changes the visible result and emits
`INPUT_OK` into the native diagnostic. Page loading, visible painting and actual
input are separate checks. `RESULT loaded=1 input=0` is not input acceptance.
The probe exits after successful local input or when closed by the user.

The local fixture also contains independent textarea and contenteditable controls.
Observational listeners report pointer targets, focus, key/character codes,
modifiers, selection and text length. They never assign values or cancel input.
Only the original input and Check button can emit the acceptance marker; typing
into an independent control does not satisfy that gate. The diagnostic records
lengths rather than the entered text.

Use this sequence: local paint/input, public HTTPS paint, Blizzard login page,
then the full Battle.net client. A probe pass does not qualify Battle.net login.

For persistent navigation, set CEF_PROBE_STAY_OPEN=1. The local input marker
then records success without closing the browser. The page deadline still
applies. A framed UTF-8 file C:\cef-probe\navigate.txt accepts increasing IDs:
ID, newline, URL/INSPECT/QUIT, newline, END, newline. URLs must start with
http://, https:// or file:///. INSPECT logs computed document background, protocol
and the local fixture controls' rectangles, focus and input type/read-only/disabled
state; it never reads input values. The
same inspection runs after a main-frame load. QUIT requests normal closure.
Clear an old navigation file before starting a new browser instance because its
ID counter starts from0. These are diagnostic controls, not a Battle.net UI.

The normal Chromium --in-process-gpu switch places software output in the
browser process. The independent foreign GDI fixture tests the separate
foreign-process drawing path. Observe the rendered page and input separately;
neither a load callback nor a selected switch establishes acceptance.
The Blizzard fork changes C API layouts beyond global settings. Verify a host
method table against the installed binary before adding host interface calls;
the public header fingerprint alone does not establish matching layouts.

`cef-session.c` is a small static Linux launcher for the maintained Windows
probe runner. It sets the prefix, small Wine relay and CEF diagnostic controls
before execing `/usr/bin/wine` with its absolute argv[0]. This keeps the Native
shell command short. Build with the pinned musl-clang, stage under
`/home/aros/cef-session`, and launch it through LinuxHost with a fresh entropy
seed and unique logs. The runner's first job should remain the memory gate;
submit the CEF diagnostic only after that job exits0. Its session bound is1hour;
CEF's page bound is20minutes after initialization, or5minutes with the
launcher's `--quick` argument. Those are diagnostic bounds,
not whole-application performance promises.

For a local scheduled-pump/OSR control beside an active client, build
[win-cef-launcher.c](win-cef-launcher.c) as ARM64 with `-std=gnu11 -Wall -Wextra
-Werror -O2 -static -municode`. Pass the quoted probe executable path and a fresh
log label as its two arguments. It starts the probe with CREATE_NO_WINDOW and
explicitly inherited standard handles, avoiding an additional console server.
Its child selects the local page, scheduled pump, windowless rendering and a
300second page deadline. The outer Wine/VM bound must also cover initialization.

Submit this launcher through the auxiliary runner. CEF_LAUNCH_CREATED and launcher
exit0 establish process creation only; they do not establish CEF initialization,
painting, termination or resource cleanup. Track the reported child PID and the
labelled events through RESULT, saved bitmap inspection and process exit. Do not
count a blocked console write before LOAD_LIBRARY as a CEF or IPC failure.

For controller profiling, omit `--no-profile`. `--file-faults` retains complete
fault/refusal and guest exception records in the host log while omitting their
serial copies; application output and process exits remain mirrored. The
`faults ms(count)` counter measures the elapsed demand-fault service path,
including diagnostics. Phase and syscall counters share the reported interval.
This option changes observation output only; it does not change fault results.
