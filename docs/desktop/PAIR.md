<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Concurrent Windows editor instances

Each Native WineRun accepts an optional session identity of1..32 lowercase ASCII
letters. The launcher and coordinator validate it independently. Document,
stdout and destructive open-test paths include that identity. WineProcess builds
the Windows command line in normalized process parameters; the editor obtains
its identity through genuine GetCommandLineW. The same PE can select its own
document without recompilation. Unnamed launch preserves the W-CON profile.
The [single-session evidence](session-evidence.json) qualifies this boundary,
not simultaneous execution or general Windows argument parsing.

## Pair acceptance

Run two Native coordinator processes and two genuine Windows ARM64 instances
in one fresh locked VM, with distinct session identities, documents and visible
windows. Independently identify both address spaces and application states.
Switch focus with physical QMP clicks; typing must change only the intended
EDIT. Open/save/reload both documents and verify exact, distinct Native bytes.
Close one process, require its clean resource retirement, then edit/save the
surviving instance again before closing it cleanly. Keep W-CON as a regression.

The debugger must distinguish domains even when both PEs use the same virtual
addresses. Bind each observed process command line and code signatures before
retaining its physical probe mapping. Never treat one mapping as both instances,
and never inspect a retired process's freed pages after close. Screenshots alone
cannot establish independence or focus correctness.

## Focus and clipboard boundaries

The Native keyboard/pointer subscription includes ACTIVEWINDOW and
INACTIVEWINDOW. The Wine event consumer relinquishes its own domain foreground
on kind2 only if the event HWND remains both active and foreground. The private
internal NULL-HWND request clears only the caller's selected input; public NULL
requests and attempts to clear another input are refused. Wine then runs its
normal activation/focus callbacks. Stale deactivation for another window does
not clear a newly active window. [Actual Native focus transitions](native-focus-evidence.json)
qualify physical loss/return, exact handles/text and a composite dialogue/document/
clipboard regression. The [two-process observation](pair-evidence.json) records physical activation,
peer deactivation, independent document cycles and continued survivor editing;
its strict supervisor verdict controls acceptance. Mouse capture and held-modifier transfers are separate gates.

Shared clipboard storage does not supply a global USER handle namespace.
The foreign mapper verifies the complete canonical WINDOW identity and the
resident owner token. [Actual clipboard-owner evidence](clipboard-owner-evidence.json)
qualifies physical alpha copy/beta paste, beta ownership acquisition and the real
WM_DESTROYCLIPBOARD received by alpha EDIT, with clean paired rundown. Reverse
paste after ownership transfer, broader formats and blocked receiver behavior
have separate gates.


## Service-work routing prerequisite

API31 take() is a global trusted-worker scan. Two independent Native domain
controllers cannot assume its next packet belongs to their own image-transfer
state. The [actual pair baseline](pair-routing-evidence.json) fails before GUI
waits at the transfer phase assertions; independent debugger registers and the
production global-scan source are retained. This is not a pair acceptance pass.

The generic core candidate adds API32 take_domain(domain,work), guarded by live
managed-domain ownership in the protected dispatcher. The selected-space
mechanism leaves other requests queued and retains original worker-bound
completion. Its sanitized HOST mechanism gate and protected-dispatcher source gates pass.
The isolated API32 kernel passes the actual QEMU W-CON regression, including
file/stdout checks, joined workers and zero domain resources. Legacy global
take remains available for intentional global workers. Pair acceptance requires
the independent two-editor and survivor gate below.

Build a separately receipted kernel component against the frozen SDK, prove
baseline allocated-section/relocation equivalence, then qualify the candidate
with matching API32 headers. Keep reference SDK/images and product pins intact.
Native coordinator builds must opt into take_domain; compiling the helper or
re-running the API31 pair baseline cannot prove the fix.

## Diagnostic memory budget

Two concurrent Wine GUI processes exhaust the frozen 128MiB stage2 reservation's
code-page arena. Independent loader entry/return inspection records
STATUS_NO_MEMORY for win32u/gdi32 before Wine reports a dependency failure.
The diagnostic launcher can select a 512MiB reservation in its owned bundle
inside the existing 1GiB guest. The bundle verifier checks unchanged component
payloads and records the memory-size/digest delta; reference images, SDK and
product pins are preserved. This is a component diagnostic, not coherent SDK
qualification or a product memory recommendation.

The pair observer reads actual EDIT text through GetWindowTextW at creation
and focus snapshot boundaries. Initial text and peer state must be observed
from the real controls before destructive open/reload actions.
