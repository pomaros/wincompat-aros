<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# The Wine tree on an AFS+ volume

The Linux tree LinuxHost serves (Wine, the prefix, the Battle.net client) can
live on an AFS+ volume instead of the FAT work volume. AFS+ is our own
filesystem (`../afsplus`): 64-bit file sizes, symlinks, POSIX modes,
extended attributes, a journal. Windows programs never see the real
filesystem, Wine does, so nothing requires FAT.

State on 2026-11-12, lab `Build/w-gdb-lab`: Battle.net starts from the AFS+
volume and reaches its login page. It is slower there than on FAT today; the
figures and the reasons are at the end.

## Build the handler for the lab

The handler must be built against the SDK the lab's system comes from:

```sh
cd ../afsplus
AFSPLUS_AROS_SKIP_M68K_ABI=1 \
AFSPLUS_AROS_HANDLER_OUTPUT="$PWD/build/lab-handler/afsplus-handler" \
AFSPLUS_AROS_SDK_ROOT="$HOME/Source/aros-project/Build/w-gfx-main-sdk/bin/apple-aarch64" \
AFSPLUS_AROS_BUILD_TOOLS_ROOT="$HOME/Source/aros-project/Build/w-gfx-main-sdk/bin/darwin-aarch64/tools" \
AFSPLUS_AROS_EXPECTED_PLATFORM=apple-aarch64 \
AFSPLUS_AROS_PROFILE_ID=lab-apple-aarch64-smp \
tools/check-aros-ffi.sh
```

`AFSPLUS_AROS_SKIP_M68K_ABI=1` leaves out the m68k header checks, which need
a toolchain this lab does not use. The script ends with `[aros-ffi] PASS`.

## Create the volume and attach it

```sh
cd ../afsplus && cargo build --release -p afsplus-tools
target/release/mkafsplus --size-mib 32768 --label Wine --case-insensitive \
    ../Build/w-gdb-lab/profile/runtime/Wine.afs
```

An AROS volume is case-insensitive, and Wine wants that too. The image is a
raw file without a partition table, sparse on the host.

In the profile's `command.json`, add a second disk after the system disk's
device (the lab tool accepts data disks under the profile's `runtime/`):

```json
"-blockdev", "{\"cache\": {\"direct\": false, \"no-flush\": false}, \"driver\": \"raw\", \"file\": {\"driver\": \"file\", \"filename\": \".../profile/runtime/Wine.afs\"}, \"node-name\": \"wine\"}",
"-device", "virtio-blk-pci,drive=wine,disable-legacy=on"
```

## Mount it in the guest

`virtio.device` numbers a unit `(controller << 12) | unit`: the second disk is
unit 4096, not 1. The mount entry (`Build/w-gdb-lab/WINE.mount`):

```text
WINE0:
FileSystem = VMWORK0:System/L/afsplus-handler
Device = virtio.device
Unit = 4096
BlockSize = 4096
Surfaces = 1
BlocksPerTrack = 1
LowCyl = 0
HighCyl = 8388607
Reserved = 0
Buffers = 64
BufMemType = 1
MaxTransfer = 0x100000
Mask = 0
StackSize = 262144
Priority = 5
GlobVec = -1
DosType = 0x4146532b
Activate = 1
#
```

`HighCyl` is the image size in 4096-byte blocks minus one. After each boot:

```sh
export BNET_PROFILE=.../Build/w-gdb-lab/profile BNET_LAB=.../Build/w-gdb-lab/lab
tools/bnet-lab.py put ../afsplus/build/lab-handler/afsplus-handler VMWORK0:System/L/afsplus-handler   # once
tools/bnet-lab.py put ../Build/w-gdb-lab/WINE.mount VMWORK0:System/WINE.mount                        # once
tools/bnet-lab.py run "Mount WINE0: FROM VMWORK0:System/WINE.mount"
```

`Info` then lists `WINE0:` as an AFS+ volume named Wine. A mount that fails
writes `[AFSPLUS] mount failed at ...` to the serial log; `open-device: error
218` means the unit number is wrong.

## Populate it and run from it

In the guest, from the FAT tree (57 s for 2.5 GB):

```text
Copy VMWORK0:linux WINE0:linux ALL CLONE QUIET
```

From the Mac, with the VM stopped, mount the image and copy with ordinary
tools: `../afsplus/tools/afsplus-image-mount.sh`, described in
`../afsplus/testing/image-workflow.md`. Never mount an image a running VM
has open.

Run a session from the volume:

```sh
BNET_ROOT=WINE0:linux tools/bnet-lab.py session NAME CONTROLLER
```

`BNET_ROOT` becomes LinuxHost's `--root`. The guest agent transfers files to
`VMWORK0:` only, so the lab tool stages transfers to another volume there and
copies them in the guest.

## What it costs today

Same kernel, controller and prefix; first touch of each file of `system32`,
nothing else running:

| | Linux | FAT | AFS+ |
|---|---|---|---|
| stat of a file | about 0.3 us | 236 us | 505 us |
| open, read 4 KiB, close | | 671 us | 1 160 us |
| list the directory | 46 us | 279 us | 3 503 us |
| pread 4 KiB | 0.22 us | 38 us | 47 us |
| pwrite 4 KiB | 0.27 us | 32 us | 110 us |

A Battle.net launch: DevTools after 48 s and the login page after 182 s on
AFS+, against 13.5 to 18.8 s and 84 s on FAT (one run each).

Where the time goes:

- LinuxHost resolves a path through about thirty DOS packets (a lock and an
  examine per component, probes for the `.@sl` files that stand for symlinks
  on FAT), and the POSIX layer spends five packets on a positional read.
  This is above the filesystem and costs the same on any volume.
- A packet costs about twice as much on AFS+ as on FAT, and the classic
  directory enumeration twelve times as much.
- LinuxHost uses none of what AFS+ offers to avoid those packets
  (`../afsplus/api/afsplus_ext_packet.h`): positional read and write, lookup
  and stat by object, batched directory reads, attributes, change
  notification, commit policy.

Next: an AFS+ backend in LinuxHost over those extension packets, real
symlinks and modes instead of the FAT emulations, then the per-packet cost
and SMP in the handler.
