<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Reading an application's open Native log

`tools/native-log-copy.c` is a diagnostic AROS program for reading a live POSIX
file descriptor when an exclusive Native handle prevents a second pathname
open. It requires the matching fd.library/POSIX provider ABI. The builder
extracts private header snapshots from the selected SDK's recorded core
revision; it does not assume the current source checkout matches that SDK.

```sh
python3 tools/build-native-log-copy.py --sdk SELECTED_SDK_BUILD \
  --core ../aros-core --cross ../aros-crosstools --out OUTPUT
```

Deliver `FDLogCopy` through the Native development transport and run `--selftest`.
Require `SELFTEST_PASS` and command rc0. Obtain the actual descriptor from an
independent controller inspection; do not use a Windows HANDLE as a Native fd.
Then run:

```text
FDLogCopy NATIVE_FD EXPECTED_BASENAME NEW_NATIVE_OUTPUT
```

The reader holds the FD registry guard against descriptor retirement and the
provider's own I/O semaphore against concurrent cursor operations. It verifies
the actual file's basename, saves the DOS cursor, reads up to64KiB from the
beginning, restores the cursor, verifies equality, then releases both guards
before creating its output. `COPIED` and rc0, equal before/after positions and
an independently retrieved output establish a snapshot. At the64KiB cap,
completeness is unproven. Original writes/contents and protection modes are not
changed. This is an ABI-bound diagnostic, not a replacement POSIX implementation.

The provider must withdraw the registry entry before destroying its descriptor;
the selected SDK's POSIX provider follows that ordering. The filesystem packet
path must not consume fd.library while the registry guard is held. Other
providers, changed private layouts and arbitrary filesystems need separate
qualification. The selftest checks raw read/restore on an exclusive file; the
actual application's rc, name, byte count and restored cursor are separate
integration evidence. DupLockFromFH/OpenFromLock cannot be assumed to accept an
exclusive lock, so the reader does not rely on that mechanism.
