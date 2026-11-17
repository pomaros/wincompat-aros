# Native M1 and QEMU sysbench comparison

Three runs per platform, all 26 rows complete. Values are median nanoseconds per operation. A ratio above one means the native measurement takes longer. This compares the recorded workloads; CPU count, kernel, SDK, storage and cache state differ.

| Operation | Native M1 ns | QEMU HVF ns | Native / QEMU |
|---|---:|---:|---:|
| getpid | 1541 | 434 | 3.551 |
| clock_gettime_boot | 2050 | 618 | 3.317 |
| clock_gettime_libc | 32 | 15 | 2.133 |
| rt_sigprocmask | 35 | 9 | 3.889 |
| getrusage | 1535 | 432 | 3.553 |
| sched_yield | 2266 | 659 | 3.439 |
| pipe_write_read_1 | 2615 | 1195 | 2.188 |
| pipe_write_read_4k | 11868 | 5892 | 2.014 |
| epoll_wait_empty | 1004 | 449 | 2.236 |
| pread_4k | 8757 | 2042 | 4.288 |
| pwrite_4k | 2091983 | 48830 | 42.842 |
| fstat | 2949 | 567 | 5.201 |
| stat_path | 4070 | 1058 | 3.847 |
| open_close | 112074 | 7813 | 14.345 |
| getdents_dir | 7291 | 1895 | 3.847 |
| stat_missing | 3526 | 796 | 4.430 |
| each_file_stat_1 | 27952 | 7345 | 3.806 |
| each_file_open_read_1 | 154285 | 14553 | 10.602 |
| each_file_stat_2 | 23881 | 4613 | 5.177 |
| each_file_open_read_2 | 138101 | 12583 | 10.975 |
| readlinkat | 3402 | 873 | 3.897 |
| mmap_munmap_64k | 6037 | 1656 | 3.646 |
| mmap_touch_munmap_64k | 42353 | 16698 | 2.536 |
| mprotect_64k_toggle | 36952 | 19002 | 1.945 |
| mprotect_4k_toggle | 6096 | 2235 | 2.728 |
| thread_ping_pong | 13431 | 3694 | 3.636 |

Native: installed generation9, 8 CPUs, internal NVMe AFS+, 20000 repetitions. QEMU: 2 CPUs, AFS+ via virtio-blk, 8000 repetitions, retained runs f8-1 through f8-3 from 13 November. Each directory traversal covers seven regular files on both sides. The identical benchmark binary has SHA256 `0fee09fb4176a62a9bf6d014fb45b3f4929461759798cae150816c8dd2cdf13f`.

The pwrite result (native median 2091983 ns) and open/close costs need attribution before optimization. Functional completion does not establish performance parity.

[All runs, counts, identities and limitations](m1-sysbench-comparison.json). [Native execution and cleanup evidence](m1-sysbench-evidence.json). Raw QEMU logs and command receipts are retained privately in `pomaros-native/run/m1-audio-resume/qemu-reference/`, with verified copy hashes.
