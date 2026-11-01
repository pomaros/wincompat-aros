<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Porting the Wine GUI implementation boundary

## Proven entry point

The [native capture](user-init-evidence.json) reaches real user32 process
initialization and NtUserInitializeClientPfnArrays, syscall0x147a. It verifies
17 ANSI and17 Unicode procedure slots,11 empty workers, the PEB callback table
and the ntdll Button/Edit forwarding functions. The initial inspector expected
raw user32 addresses and failed; ntdll/rtl.c explains the actual indirection.
The corrected capture and symbol checks establish the original thunk contract.
The [direct PE implementation](direct-init-evidence.json) enters real init_user
instead of sending that thunk to the native service table. Window creation is
a later gate.

The [layout fixture](../../tests/w-gui/user-layout.c) checks the pinned table
sizes, offsets, control indexes and syscall ID in every GUI probe build.
The build receipt binds its header inputs. Adding the gate leaves the Windows
probe binary unchanged.

## Initialization is more than a procedure registry

Wine win32u/class.c copies the procedure table and runs init_user once. That
routine initializes startup information, shared session state, GDI, system
parameters, window station and the desktop class. Returning success after
copying procedure addresses would omit necessary semantics. Preserve the
initialization sequence and subsequent Windows window/message behavior.

## Guest implementation boundary

Wine's win32u implementation runs within the isolated compatibility address
space, keeping Windows pointers and callback execution there. Native AROS
providers own window handles, input and presentation through copied or explicitly
shared buffers. Wine server state and cross-instance ownership require a separate
service boundary; native code must not dereference guest pointers.

The direct DLL link, load/unload and native service boundaries have separate
evidence below. Window presentation, messages, input and complete GUI behavior
require their own runtime gates. The console transport remains a regression
through the same genuine NT DLLs and native service bridge.

## Explicit guest profile

The Wine patch queue provides an opt-in `WINE_AROS_GUEST` PE profile, a private
NT-backed mutex/once adapter and Windows SEH code generation. The complete46-object
implementation profile compiles and links an ARM64 DLL. The original nine-object
tool remains a focused component build. DLL lifecycle and entry into init_user
are verified separately from window operations.
See [build and runtime evidence](guest-profile-evidence.json) and the
[Wine profile contract](https://github.com/pomaros/wine-aros/blob/main/docs/AROS-GUEST-WIN32U.md).

The earlier declaration-only pthread experiment is superseded by the real
adapter. Contended run-once requires keyed-event services; generated SEH tables
require a functioning exception dispatcher. These semantics need runtime tests
before concurrent GUI initialization or exception recovery can be claimed.

The [direct module build](module-evidence.json) compiles all46 objects and
links a genuine ARM64 DLL, retaining1540 Wine spec exports/ordinals and four
implementation helpers. [Process-wide TLS clearing](tls-evidence.json) qualifies
the load/export/query/unload path under AROS/QEMU. The [direct initialization
capture](direct-init-evidence.json) reaches init_user's SystemBasicInformation
query. The [native system profile](system-basic-evidence.json) and
[extended registry opens](open-key-ex-evidence.json) supply its next initialization
services; [key creation](create-key-evidence.json) supports the font hierarchy, and
[typed values](registry-values-evidence.json) carries actual font/system settings.
[Window-station ownership](winstation-evidence.json) lets Wine create and assign
WinSta0. The [common shared-object store](shared-objects-evidence.json) owns
allocation/publication independently of classes. [Desktop ownership](desktop-evidence.json)
adds actual Default creation, thread binding and RO metadata; Win32u registers
its built-in Desktop and Message classes. [Root ownership](root-windows-evidence.json)
supplies genuine USER handles/window payloads. Independent inspection reaches
the application entry, observes Explorer refusal and Wine's force1 fallback,
then consumes a real [queue locator](queue-evidence.json). The
[property lookup](properties-evidence.json) for __wine_display_device_guid
returns the ordinary absent value. [NT atom queries](atom-query-evidence.json) now return their real errors/data.
The display manager's Enum creation denial is corrected by explicit private
registry grants. [Native mutants](mutant-evidence.json) supply the actual display
initialization mutex and its acquisition. [Key metadata/enumeration](key-metadata-evidence.json) returns the real key
state or errors. [Value enumeration](value-enumeration-evidence.json) advances
Wine into its virtual-adapter metadata. [Native entropy](system-entropy-evidence.json)
satisfies SystemInterruptInformation for uuid_create. The next actual request
was NtAllocateLocallyUniqueId0x68; [native shared identifiers](luid-evidence.json)
satisfy it through utility51. [Registry links](registry-links-evidence.json)
support its real video aliases. [Value deletion](value-delete-evidence.json)
lets Wine continue into display-mode storage. The next missing server call is
set_winstation_monitors(opcode173), carrying its actual monitor geometry/DPI.
Monitor publication, visible windows, messages and input/rendering need separate
integration. [UTF-8 conversion and shared-reader SRW locks](pe-services-evidence.json)
pass separately under AROS/QEMU.

The remaining implementation must resolve imports and host-library loading, preserve
Wine server/session initialization, and connect a native window provider with
explicit object ownership, event delivery and cleanup. Qualify the window/edit
probe before the document and concurrent-instance acceptance. Preserve W-CON
as the baseline. No success reply for0x147a, GUI rendering or x64 execution is
established by this build profile.

## Server and callback link contract

The object dependency inventory contains120 external symbols after subtracting
compiled definitions (excluding syscall.c). Many are existing NT/CRT imports;
this is not a count of missing services or a completed DLL link. The critical
boundaries are `wine_server_call`, `KeUserModeCallback` and module initialization.

The PE `wine_server_call` export in ntdll/loader.c forwards to WINE_UNIX_CALL.
Linking that export alone cannot make the server protocol work in this backend.
The Unix ARM64 `KeUserModeCallback` constructs a copied callback frame and enters
KiUserCallbackDispatcher; `NtCallbackReturn` restores its previous frame. The [guest callback implementation](callback-evidence.json) preserves nested
frames and copied arguments using the original ntdll dispatcher. It requires
its own per-thread state and does not perform native pointer dereferences.
Exception unwinding and native-initiated callbacks are separate work. Simply calling a window procedure
cannot replace this contract. GetStockObject also has an internal definition
and imported call sites under this profile; resolve that declaration boundary
without introducing a circular gdi32 bootstrap dependency.

The [checked server wire codec](server-wire-evidence.json) serializes Wine's
fixed64-byte unions and five data descriptors into copied bytes, preserving
server failure status and validating replies before writes. HOST sanitizers
and real Wine PE layout compilation cover this component. The native channel
connects it to the qualified atom/class/session services described below. Shared session initialization also
requires the actual named session section and valid system allocation metadata.

The [fragmented native channel](server-channel-evidence.json) supplies copied
packet admission and per-thread transaction ownership behind an explicit runtime
option. Without an explicitly enabled provider, it refuses execution.
The [guest Wine call client](server-client-evidence.json) binds the codec and
channel for the explicit guest profile. Implement real server/session object
semantics before expecting successful desktop initialization. Do not treat a transport
acknowledgement as successful GUI initialization.

The [global atom provider](server-atoms-evidence.json) supplies add/find/query/delete
for real Wine requests, using pinned Unicode case data and reference counts.
It is explicitly enabled and shared across threads of one controller. The [class provider](class-evidence.json) and [shared mappings](shared-view-evidence.json)
consume these identities. Multi-process server ownership and actual window
objects are separate desktop requirements.

The [user atom namespace](user-atoms-evidence.json) adds Wine's28 predefined user
names plus add/name queries, separately from global atoms while sharing the case
map. This supplies name identity, not window class ownership or shared metadata.
Wine server/class.c allocates class_shm_t in the session's shared-object store;
Win32u maps \KernelObjects\__wine_session read-only and consumes seqlock-protected
objects directly. A class reply containing invented locators would not satisfy
that contract. The frozen restricted API30 offers create/attach/commit/close of
shared backing but no controller buffer read/write entry. The [qualified API31 primitive](shared-copy-evidence.json) adds bounded controller copies
through the opaque shared handle, with ownership checks, executable-view refusal
and atomic eight-byte transfers. Its HOST checks and coherent two-CPU AROS/QEMU regression pass, followed by
the real Wine console/global-user-atom regression. This primitive does not implement Wine session allocation or classes.


The [named section layer](named-section-evidence.json) provisions actual native
shared storage under `\KernelObjects\__wine_session`. Real Wine open/query calls
pass on three Windows threads with independent handle rights and complete
teardown. The initial extent is checked against pinned session/object layouts.
The [shared-view path](shared-view-evidence.json) maps the backing read-only,
and [class objects](class-evidence.json) publish actual locators and metadata.
These services do not supply native window objects or desktop input.


## Desktop-root implementation sequence

The pinned server/window.c:get_desktop_window requires real per-desktop root
objects. A force0 request returns existing roots or zero; force1 creates the
Desktop and Message roots. Win32u's corresponding caller attempts Explorer
between these requests and has a genuine failure fallback. Unsupported process
creation must remain a failure rather than inventing a child process.

Implement and verify these dependencies in order:

1. A native USER table separate from NT handles, publishing the pinned session
   user_entry layout. Preserve generation checks, Wine's truncated-handle lookup,
   object type, process/thread identity and shared locator. Publish uniq last;
   revoke it before freeing the referenced object. Check write failures and
   stale reuse against the real read-only guest mapping.
2. Window-owned class references and desktop lifetime. Unregistering a class
   with live windows must fail; root windows detach from the creator thread
   while remaining owned by their desktop. Process rundown destroys windows
   before desktop/class/shared storage.
3. Root window records with actual shared window_shm_t, class locator, DPI,
   styles, geometry and valid USER handles. Implement request144 and exercise
   force0, force1, repeated calls, separate desktops and complete teardown.
4. Continue the actual Windows probe under the independent debugger, then
   integrate the observed message-queue and native presentation requirements.
   Root creation alone does not qualify drawing, text, input or the editor.

The existing common object store owns object payload slots; the USER table
occupies the fixed session header. Both must share the same fail-stop policy.
Class-window references and explicit desktop-owned roots implement these
ownership prerequisites. Root detachment releases the creator's class reference,
as pinned Wine does. Their evidence does not qualify message queues or visible
window behavior.


Station-owned monitor arrays publish their serial to each desktop shared
payload, including initialization of later desktops. [Monitor evidence](monitor-topology-evidence.json) covers data and shared
publication. Generic client USER allocation/free (server277/278) uses this same
session table; [client evidence](client-user-evidence.json) includes actual icon
allocation during Wine startup, followed by callback return. These identities
remain separate from pixels, presentation and input.


[Ordinary window lifecycle](window-lifecycle-evidence.json) adds native server
creation/destruction, retained class/desktop ownership, actual queue preparation,
parent/owner relationships and shared USER metadata. The diagnostic application
obtains its main HWND; [scalar metadata](window-info-evidence.json) initializes its styles and
private storage. [Initial rectangle queries](window-rects-evidence.json) supply its next
screen-relative reads. [Region query integration](clipping-evidence.json) handles the custom-region
lookup (server161, surface0) and visible-region queries (server160). The
[placement integration](placement-evidence.json) accepts server155 and owns
pending paint/QS_PAINT. [Hierarchy queries](hierarchy-evidence.json) support point-child enumeration153
and the related parent/list/class/tree contracts. The next observed unsupported
request is title storage158. Native presentation and interactive behavior require further
providers and acceptance beyond this handle allocation.


The [region algebra foundation](region-algebra-evidence.json) supplies owned
canonical union/intersection/subtraction and failure-atomic translation. Its
HOST differential/failure tests and AROS object compilation precede window
linkage, visible-region request serialization and painting integration.

Native157/158 retain real Wine window text with bounded owned UTF16 storage,
short replies/full unit count and lifecycle cleanup. Genuine Windows fragmented
requests pass under AROS; [evidence](window-text-evidence.json). This is title
data ownership, not text rendering or native presentation.

Native149 reparents real windows or irreversibly orphans on NULL, preserving
parent lifetime and descendant cleanup. Cycles/root/orphan use are rejected;
cross-thread input attachment is unsupported. [Evidence](window-parent-evidence.json).

Cursor279 query/ICON identity/display-count pass from Windows under AROS.
Position/clip production, cursor images and foreground notification are pending.
[Evidence](cursor-evidence.json).

Actual EDIT measurement faults in ScriptString_pSize after GetTextMetricsW
fails and leaves the script cacheNULL. The diagnosed frontend394d33a5 lacks an enabled FreeType
backend. [Diagnosis and static dependency build](font-diagnosis.json); no font
rendering acceptance. Service0x15 is NtQueryDefaultLocale in the pinned dispatcher.

The static FreeType guest backend compiles/links and loads under AROS with
full W-CON regression. Genuine GUI startup enters font file loading; readonly
raw section mapping, font deployment and glyph qualification are pending.
[Evidence](font-backend-evidence.json). Preserve the qualified earlier DLL and
select each frontend explicitly in commands; no silent artifact replacement.

Readonly whole-file snapshot sections and MEM_MAPPED views pass actual Windows
byte/protection/lifetime checks. [Evidence](readonly-file-evidence.json). Font
deployment, metrics and glyphs remain separate acceptance.

A controlled Wine Tahoma memory font passes actual Windows GDI metric, extent
and grayscale glyph checks under AROS/QEMU. The extracted bitmap is real GDI
output; native window presentation remains pending. Process-owned builtin
class caches are destroyed after windows drain, before zero-resource checks.
[Evidence](font-glyph-evidence.json).

The editor diagnostic can embed a licensed font through standard Windows
memory-font APIs. With pinned Wine Tahoma it advances to redraw_window165,
INVALIDATE|ERASE with client rectangle[1,1,435,17] for the EDIT child.
[Observation](editor-font-evidence.json). Native presentation remains pending.

Native redraw request165 is qualified for owned regions/paint queue by [the redraw evidence](redraw-evidence.json). This does not provide WM_PAINT delivery or native presentation.

The [native window bridge](NATIVE-WINDOWS.md) owns Intuition lifetime via copied messages from the AROS guest user driver. [Qualification and limits](native-window-evidence.json) distinguish direct Windows bridge tests from the editor and pixel/input delivery.

[Owned posted messages](posted-message-evidence.json) cover send_message119/MSG_POSTED, post_quit_message120 and get_message122 for queued posts/quit. Synchronous sends, WM_PAINT construction and hardware delivery require separate providers.

[Layered attributes](layered-evidence.json) cover owned get/set275/276, style reset and first-set frame/child invalidation. These scalar/paint semantics are separate from alpha/color-key composition.

[Update-region and WM_PAINT evidence](update-region-evidence.json) covers163 and queue-generated paint messages. The editor reaches a [direct shared tick-data read fault](tick-data-diagnosis.json), before complete painting or native pixel acceptance.

## Executed upstream assertion subset

The [source-bound inventory](wine-subset-evidence.json) records actual Windows
ARM64 execution of Wine user32 uitools SubtractRect, EqualRect, IsRectEmpty and
SetRect function bodies. They are byte-identical to the pinned source; an
explicit fail-fast adapter executes36 assertions per process before the paired
GUI workload. This is not execution of the complete upstream winetest runner.
FillRect and other suites are unexecuted, not counted as passes. HOST provider
checks and custom application scenarios retain their separate evidence classes.
