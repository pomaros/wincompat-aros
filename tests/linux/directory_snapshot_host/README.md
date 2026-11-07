# Native directory snapshot HOST check

Run `python3 tests/linux/directory_snapshot_host/run.py --out /ABS/FRESH-OUTPUT`.
The production DOS ExAll snapshot is compiled with modeled DOS buffers under
address and undefined-behavior sanitizers. Cases cover final partial batches,
empty intermediate batches, filename decoding, directories and encoded symbolic
links, malformed pointers/strings/counts, I/O and allocation failures, and cleanup.
Seven independent semantic negative controls must fail.

This is a HOST model, not a Native ABI or filesystem qualification. Use the
[directory probe](../directory-snapshot.c) for complete mounted-disk enumeration,
a retained writer, names/types and normal teardown. The [Linux probe index](../README.md)
describes its installed-directory timing mode and separate fixture-only mode.
