<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Local RPC marshalling control

The ARM64 program registers a private `ncalrpc` interface and starts a separate
client process. A generated NDR stub marshals a 288-byte array; the server
returns its checksum. The parent checks the child exit, stops listening and
unregisters the interface. Parent and child write `rpc-parent.log` and
`rpc-child.log` under `C:\cef-probe` in the selected Wine prefix.

Generate the stubs in a fresh output directory with Wine11.0 WIDL:

```sh
RPC_SOURCE=/absolute/wincompat-aros/tests/linux/rpc-probe
widl -b aarch64-w64-mingw32 -Oif \
  --prefix-client=client_ --prefix-server=server_ -h -c -s \
  "$RPC_SOURCE/probe.idl"
aarch64-w64-mingw32-clang -std=gnu11 -O2 -Wall -Wextra -Werror \
  -Wno-missing-field-initializers -I. -include "$RPC_SOURCE/rpc-abi.h" \
  -static -municode -mwindows "$RPC_SOURCE/probe.c" probe_c.c probe_s.c \
  -lrpcrt4 -o rpc.exe
```

The ABI shim selects Win64 for Windows ARM64 before parsing `rpcndr.h`.
The selected MinGW `rpc.h` otherwise identifies only x86_64/ia64 as Win64.
Wine's headers select by `_WIN64`. The generated dispatch-table initializer
omits MinGW's trailing reserved field, which is zero-initialized; the targeted
initializer warning is disabled for this build. Generated stubs stay outside
tracked sources.

Preflight the PE with `tools/pe-deps.py` and the selected native API-set schema.
Use an owned prefix and one instance at a time. A parent wait bounds the client
to thirty seconds. Require the server call with count288/checksum35184,
`RPC CLIENT PASS sum=35184`, `RPC PASS`, zero parent/child exits and controller
rundown. An exception, child timeout, missing log or listening marker alone
does not establish success.

The separate-prefix bootstrap configuration in the
[named-pipe control](../WIN-NAMED-PIPE.md) can isolate this component from
wineboot. It does not qualify normal prefix initialization. This interface
does not use service-manager context handles, install services, marshal COM
interfaces or exercise Chromium. Those operations require their own evidence.
