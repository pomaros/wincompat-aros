<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Battle.net on AROS: status and working method

This page is the single place for the current state of the Battle.net work.
It stays under two screens. History lives in the [journal](../NOTES.md) and in
Git; this page is rewritten, not appended to.

## Goal

Battle.net runs under AROS/QEMU, shows its login form, and John signs in to his
own account (he types the password and MFA himself). Diablo IV comes after.

## Acceptance check

`tools/bnet-lab.py accept` is the verdict. It passes when both hold in the real
login page:

- `requestAnimationFrame` runs at 10 callbacks per second or more;
- four characters typed on the QEMU USB keyboard arrive in the account field.

A session is not handed to John before this check passes. Structural checks
(field present, enabled) are not acceptance.

## Working method

1. One hypothesis, one experiment, one line in the table below. The line says
   what was changed, what was measured and the result.
2. A/B before archaeology: when a build worked and the next does not, swap the
   changed components back one at a time before reading Chromium internals.
3. Reproduce in the standalone CEF probe (`tests/linux/cef-browser.c`) when the
   real client is too slow to iterate on. Do not write a new launcher for it.
4. A vendor binary is never patched to make a symptom go away without a plan to
   find the cause in our layer: the same binary runs unpatched on Windows and on
   Wine/Linux.
5. Commits carry code and the updated table. Evidence stays in the run
   directory `Build/w-bnet-lab/<session>/` (`journal.jsonl`, screenshots).

## Running the lab

```sh
tools/bnet-lab.py up 14400        # boot, control server, watchdog (time bound and volume check)
tools/bnet-lab.py session lab1    # LinuxHost + Wine + job runner
tools/bnet-bringup.sh lab1 12     # runner ready, client, DevTools on 127.0.0.1:19224, wait for the login page
tools/bnet-lab.py accept          # verdict
tools/bnet-lab.py down            # flush and stop
```

The profile is `Build/w-linux-launch` (image `runtime/System.img`, 15 GiB RAM,
two CPUs, HVF). The image is written only while the VM is stopped. The Battle.net
updater restores the vendor `Qt5Core.dll`; check its hash before each cold
launch (vendor `bb171aea`, patched `397f4542`).

## Cohorts

| Name | LinuxHost | Kernel | Wine/musl/FEX | Input |
|---|---|---|---|---|
| Root14 (2026-11-08) | `75bf9b93` (`LinuxHost-lazyretry1`) | API37 `f812b0d3` | same | typed text accepted once, rendering slow and intermittently white |
| Root15 (2026-11-09) | `a79d55f9` (`LinuxHost-heldstat3`) | `28717080` (reap gate) | same | no input, `requestAnimationFrame` never fires; never tested fresh |

## Open questions, in order

1. A fresh session passes (E2). When does it stop passing, and what happened
   just before (self-update, idle time, a window event)?
2. Why does the page load take from 2 to more than 12 minutes from one launch
   to the next (E1)?
3. Does the client load and stay responsive with both CPUs (`--smp`)? E4
   shows the stall is CPU starvation on vCPU 0, not a lost wake-up. The 11-08
   SMP comparison measured one round trip's latency, which a second CPU cannot
   improve; the client's load is many processes at once.
4. Is the monotonic clock identical across processes?
5. What does the Qt timer patch hide in our message-queue or timer layer?
6. Does Chromium's native window occlusion tracking hide the compositor
   (`--disable-features=CalculateNativeWinOcclusion`)?

Settled: the real client already runs with `--in-process-gpu` (the monitor
passes it), so cross-process drawing is not involved.

## Known costs

- The controller is a polling loop: about 8 s of CPU per 10 s wall while the
  client idles (`[LX] time/` lines), on the single CPU it shares with Wine.
- Battle.net self-updates about once an hour and restores `Qt5Core.dll`;
  `bnet-lab.py up` puts the patched file back.

## Experiments

| # | Date | Change | Measure | Result |
|---|---|---|---|---|
| E0 | 11-10 | Read `cef-input-component3.log` from the stopped image | harness reaches CEF? | No: x86 child dies before CEF with a Wine stack overflow, same as Component2. Harness abandoned. |
| E1 | 11-10 | Fresh Root15 cohort, session `lab1` | acceptance check within minutes of launch | Not reached: navigation to the login URL never committed in 12 min (Root15 took 2 min). Browser process answers DevTools at once; renderer and network service fully asleep; client log silent after its self-update. Stalls are not deterministic. |
| E2 | 11-10 | Same cohort, session `lab2`, controller with per-process call histogram and socket table | acceptance check 4 min after launch, then frames every 45 s | **PASS** at 00:45 (48 frames in the sample, 4 typed characters arrive). Then frames fall to 1/s at 00:45:42 and the page stops answering at 00:52; the browser process still answers in 0.7 s. Renderer: 4 calls in 10 s, every thread blocked, main thread in a futex wait without deadline. The decline starts right after the typing sequence and during a client self-update. |
| E3 | 11-10 | Session `lab3`, audit controller (retries every blocked call 4 times a second, re-reads futex words) | lost wake-ups rescued; page loads | Page never loads in 8 min. No pipe, socket or NTSync call was rescued. 158 futex rescues are musl lock words whose waiter count changed, which needs no wake: the audit is too broad there, not evidence of a lost wake. Every Chromium child has 0 threads outside a call. A controller-level lost wake-up is unlikely; next is reading the renderer's thread stacks to see what each one waits for. |
| E4 | 11-10 | Session `lab4`: musl sends the caller frame with each request (diagnostic patch, `Build/w-unix-musl-fp`), `LinuxHost-stack1` walks it, `tools/lx-stacks.py` names it | what the frozen renderer waits for | Page not loaded after 15 min. The renderer is not deadlocked: about 45 calls/s, every wait in `server_select` (Wine server, not NTSync), `NtReadFile`/`NtWriteFile` server calls completing one after another. The system is starved: the controller serves about 1,850 calls/s, and the GDB stub shows vCPU 1 idle in all six samples while vCPU 0 runs controller, wineserver and every Chromium process. LinuxHost pins everything to CPU 0 unless `--smp` (since `413e3ca`, 11-06). |
