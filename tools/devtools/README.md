<!-- SPDX-License-Identifier: MIT -->

# DevTools from the host

A Chromium-based Windows program started with `--remote-debugging-port=9222`
listens on the loopback of the machine it runs on. `src/linux/tests/relay.c`,
run in a second controller (`relay 19222 127.0.0.1 9222`), forwards one TCP
connection at a time from the network to that port; start a second relay on
another port to run two probes at once.

| Script | Use |
|---|---|
| `cdp.py HOST:PORT METHOD [JSON]` | one DevTools call on the first page |
| `cdpwatch.py HOST:PORT SECONDS [reload\|nocache]` | network, page and console events with relative times |
| `cdpfresh.py HOST:PORT SECONDS` | crash the page's renderer, reload it in a new process, list the requests still pending every 20 s |
| `cdptrace.py HOST:PORT SECONDS CATEGORIES OUT.json` | a Chromium trace through the browser target |

All four use the Python standard library only. `CDP_TIMEOUT` (seconds) and
`CDP_MAX` (characters printed) adjust `cdp.py`.

`LinuxHost --wine-requests TEXT` complements them from below: every ten
seconds it prints the Wine server requests of the processes whose command line
contains TEXT, by request code, with the most frequent request and reply
signatures. The codes are the positions in `enum request` of the Wine tree in
use (`include/wine/server_protocol.h`).
