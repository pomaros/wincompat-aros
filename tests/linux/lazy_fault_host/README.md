<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Delayed anonymous fault repair

Run `python3 tests/linux/lazy_fault_host/run.py --out FRESH_DIRECTORY` before
committing a change to the anonymous page repair path. It compiles the actual
controller handler under ASan/UBSan against modeled page/backing operations.
The former refusal behavior must reject a delayed duplicate repair; the candidate
must accept it without another commit or clearing the existing marker.
Read-only writes, inaccessible pages, unmapped addresses and eager regions
retain their refusals. Permission-weakening and destructive-retry controls
must fail. This is HOST evidence; the kernel independently validates each
reservation/generation ticket before a payload can resume. Native memory and
concurrent Wine controls are required separately.
