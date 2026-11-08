<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Disk namespace cache

`path-cache.c` exercises the disk-backed namespace, not the in-memory /tmp tree.
Pass a fresh owned directory under /home/aros. The fixture creates and removes
that directory; it refuses to reuse an existing one.

```sh
musl-clang -O2 -Wall -Wextra -Werror -static \
  tests/linux/path-cache.c -o path-cache
```

Run the same ELF through reference and candidate controllers in the isolated
QEMU profile. Require `PATH_CACHE PASS`, root exit0, controller rundown and the
captured benchmark output. The workload checks a retained open handle across
renames, lookup after moving a cached parent directory, replacement and movement
of cached links, native case aliases and complete cleanup. Its timed phase
performs48 deep link lookups interspersed with8 unrelated file renames. Timings
under other application load are component observations, not a controlled
whole-application speedup.

The controller caches positive directory and symbolic-link kinds. Namespace
mutations discard affected names and descendant entries, including native case
aliases. Unrelated prefixes survive. Missing paths and regular-file kinds are
not cached. An attached open disk handle establishes a regular-file identity
before trying a native stat lock that the same open may refuse. Detached and
unlinked handles do not establish that identity.

This cache, like the directory snapshots, does not subscribe to independent
Native filesystem changes. Changing a cached native directory/link behind the
controller requires a new controller; writing bytes into an existing regular
file does not change its cached ancestor kinds. This diagnostic does not extend
madvise, shared-map or native filesystem acceptance.
