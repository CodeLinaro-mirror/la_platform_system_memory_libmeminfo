# Stashed Procfs & Sysfs Synthetic Memory Database

This directory stashes the real, compact, and 100% deterministic procfs and sysfs memory layout
files captured from 5 target running processes on an active Cuttlefish virtual device.

These stashed files serve as the offline testing database for verifying native tools (`librank`,
`procmem`, `procrank`, `showmap`, `wsstop`, `bugreport_procdump`) calculation accuracy and format
output matching (CSV, JSON, RAW).

----------------------------------------------------------------------------------------------------

## Captured Processes Summary

-   **PID 1**: `init`
-   **PID 552**: `zygote64`
-   **PID 651**: `surfaceflinger` (Primary target for detailed VMA parsing tests)
-   **PID 817**: `system_server`
-   **PID 4940**: `com.google.android.gms.persistent`

----------------------------------------------------------------------------------------------------

## Stashed Files Layout

For each process (under `proc/<pid>/`), we stash:
-   `maps`, `smaps`, `status`, `cmdline`, `comm`, `oom_score_adj` (Regular text files).
-   `pagemap.chunks` (Compact binary serialization of mapped virtual memory page frames).

Globally stashed system files:
-   `proc/meminfo`, `proc/vmallocinfo` (System memory stats).
-   `proc/kpagecount.chunks`, `proc/kpageflags.chunks` (Compact binary physical page count/flags).
-   `sys/block/zram0/mm_stat` (Zram device 0 stats containing compression ratio info).
-   `sys/block/zram1/mem_used_total` (Zram device 1 stats for legacy fallback parsing).

----------------------------------------------------------------------------------------------------

## Compact Binary serialization (.chunks format)

A raw pagemap file represents the entire 64-bit virtual address space of a process (occupying up
to 18 Gigabytes!). Storing raw gigabyte files in Git is impossible.

To maintain a highly lightweight footprint, we only serialized the mapped virtual memory page
frames (PFNs) inside `.chunks` files as sequential binary blocks of:
-   `uint64_t offset` (8 bytes) -> Logical file offset in bytes.
-   `uint64_t size` (8 bytes) -> Chunk payload size.
-   `char payload[size]` -> The raw binary page frames.

----------------------------------------------------------------------------------------------------

## Device Disk footprint & Sparse File Reconstruction

During test execution, `tests/smapinfo_tools_test.cpp` uses C++ `std::filesystem` and standard POSIX
calls (`ftruncate` / `pwrite`) to dynamically reconstruct the binary files as **sparse files**
at a temporary directory (e.g. `/tmp/proc/`):

-   **Logical File Size**: The logical size of reconstructed files appears to be **over 20
    Gigabytes** (matching the real process virtual address range and physical RAM sizes).
-   **Physical Disk footprint**: Because they are reconstructed as sparse files, the filesystem
    allocates physical disk blocks ONLY for the written chunks payload.
    -   Reconstructed `kpagecount`/`kpageflags` physical size: `128,231` valid present PFNs * 8
        bytes = **`1.02` Megabytes each**.
    -   Reconstructed `pagemap` physical size: Less than **`2` Megabytes** collectively.
    -   Total actual physical disk space occupied on the device `/data/` partition: **Less than `5`
        Megabytes!**
