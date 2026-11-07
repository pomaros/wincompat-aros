<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Detached process relay fixture

`spawn-relay.c` tests the small relay maintained in
[wine-aros](https://github.com/pomaros/wine-aros/blob/main/tools/linux-spawn-relay.c).
Build the fixture as a static AArch64 Linux executable with the pinned
musl-clang, then stage it and the matching relay through WineDev:

```sh
musl-clang -Wall -Wextra -Werror -O2 -static \
  tests/linux/spawn-relay.c -o spawn-relay-test
```

Under an isolated, locked, bounded LinuxHost VM session, execute:

```text
/home/aros/spawn-relay-test /usr/bin/wine-spawn-relay /home/aros/spawn-relay-test
```

The parent touches96MiB, then uses posix_spawn to exec the small relay. Both
detached and inherited-stdio cases must return RELAY_CHILD_PASS. A real child
checks argument boundaries with spaces/quotes, its environment, stdin token or
EOF, current directory, and session identity for the detached case. Pipes and
the directory start CLOEXEC; spawn actions preserve them across the relay exec.
Alternate-loader and preloader paths are deliberately absent to test fallback.
Finally the parent verifies every touched page is unchanged. Require
SPAWN_RELAY_PASS and controller done status0. The response wait is15seconds;
retain an outer bound for spawn/wait calls.

Actual api36s QEMU evidence: Build/w-wine-spawn-build1/guest{,-host}.log.
Cases complete in261/170ms; the observed forks copy only the small relay image
and take2ms. These are single observations, not broad performance acceptance.

This fixture has no installed custom signal handlers. It does not qualify
posix_spawn signal inheritance. An actual Wine integration trial using that
generic path failed because the musl transport's process-global signal-action
array is shared during its child signal resets. The revised Wine patch uses a
separate borrowed-VM callback limited to descriptor flags, execve and _exit;
it does not call posix_spawn or mutate those actions. That revised path passes
the actual PE32 memory and Agent-style HTTP IPC fixtures in wine2.log, with
runner2.log recording exit0. See wine-aros docs/LINUX-SPAWN.md for deployment,
preserved runtime identities and limitations. Battle.net login remains separate.
