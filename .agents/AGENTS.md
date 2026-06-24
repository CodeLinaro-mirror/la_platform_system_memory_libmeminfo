# Libmeminfo: Android Memory Information Library

## Overview
`libmeminfo` is a C++ library in Android designed to provide robust, efficient, and standardized
APIs for querying system-wide and per-process memory statistics. It abstracts the parsing of
various Linux kernel interfaces (primarily under `/proc` and `/sys`) and provides high-level C++
classes and helper functions.

This library is the core backend for Android's Java memory reporting APIs, such as those in
`android.os.Debug` (e.g., `getMemoryInfo()`).

---

## Key Components & Architecture

The library is structured into several key classes and files:

```
libmeminfo/
├── include/meminfo/
│   ├── meminfo.h          - Basic data structures (MemUsage, Vma)
│   ├── sysmeminfo.h       - System-wide memory accounting (SysMemInfo)
│   ├── procmeminfo.h      - Per-process memory accounting (ProcMemInfo)
│   ├── pageacct.h         - Per-page accounting (PageAcct)
│   ├── androidprocheaps.h - Android-specific heap classification
│   └── kernel_page_size.h - Kernel page size helper
├── sysmeminfo.cpp         - SysMemInfo implementation
├── procmeminfo.cpp        - ProcMemInfo implementation
├── pageacct.cpp           - PageAcct implementation
└── androidprocheaps.cpp   - Android heap stats extraction implementation
```

---

## Exhaustive API Reference

### 1. Data Structures (`meminfo.h`)

Defines the fundamental structures used throughout the library for memory accounting.

#### `struct MemUsage`
Holds standard memory metrics in kilobytes (KB).
*   **Fields**:
    *   `vss`: Virtual Set Size (total virtual address space mapped).
    *   `rss`: Resident Set Size (physical memory currently in RAM).
    *   `pss`: Proportional Set Size (RSS adjusted for shared pages: `private_pages + shared_pages /
        sharing_count`).
    *   `uss`: Unique Set Size (physical memory unique to this process: `private_clean +
        private_dirty`).
    *   `swap`: Total swapped out memory.
    *   `swap_pss`: Swapped out memory adjusted proportionally for sharing.
    *   `private_clean` / `private_dirty`: Private unmapped/mapped modified pages.
    *   `shared_clean` / `shared_dirty`: Shared unmapped/mapped modified pages.
    *   `anon_huge_pages`: Anonymous transparent huge pages (THP).
    *   `shmem_pmd_mapped` / `file_pmd_mapped`: Shared memory / File PMD mapped huge pages.
    *   `shared_hugetlb` / `private_hugetlb`: Shared/Private HugeTLB pages.
    *   `locked`: Pages locked in memory via `mlock()`.
    *   `thp`: Total transparent huge pages usage.
*   **Methods**:
    *   `clear()`: Resets all fields to `0`.

#### `struct Vma`
Represents a Virtual Memory Area (a single memory mapping in a process).
*   **Fields**:
    *   `start` / `end`: Virtual address range boundaries.
    *   `offset`: Offset into the mapped file/device.
    *   `flags`: Permissions and flags (e.g., read, write, execute, shared).
    *   `name`: Mapping name (e.g., file path, `[stack]`, `[anon:libc_malloc]`).
    *   `inode`: Inode number of the mapped file.
    *   `is_shared`: Boolean indicating if the mapping is shared.
    *   `usage`: Associated `MemUsage` statistics populated for this VMA.
*   **Methods**:
    *   `clear()`: Zeroes out the associated `usage` stats.

---

### 2. System-Wide Memory (`sysmeminfo.h` / `sysmeminfo.cpp`)

The `SysMemInfo` class parses global system statistics, primarily from `/proc/meminfo`.

#### `class SysMemInfo`
*   **Methods**:
    *   `ReadMemInfo(const char* path = "/proc/meminfo")`: Parses the entire `meminfo` file and
        caches all parsed key-value pairs in `mem_in_kb_`.
    *   `ReadMemInfo(size_t ntags, const std::string_view* tags, uint64_t* out, const char* path =
        "/proc/meminfo")`: Parses only the specific `ntags` listed in `tags` from the file, storing
        results in the `out` array. Highly optimized to stop reading once all tags are found.
    *   `ReadMemInfo(std::vector<uint64_t>* out, const char* path = "/proc/meminfo")`: Parses and
        returns values for all standard tags listed in `kDefaultSysMemInfoTags` into the `out`
        vector.
    *   `ReadVmallocInfo()`: Parses `/proc/vmallocinfo` to calculate total physical memory mapped in
        vmalloc area by the kernel (deliberately excluding binder buffers).
    *   `mem_zram_kb(const char* zram_dev = nullptr)`: Reads Zram usage from `/sys/block/zram*/`
        (either `mm_stat` or `mem_used_total`). Returns `0` if Zram is not active.
    *   `mem_compacted_kb(const char* zram_dev = nullptr)`: Calculates memory saved by Zram
        compression (uncompressed size minus compressed size).
    *   **Exhaustive Getters** (returns value in KB, or `0` if tag not found):
        *   `mem_total_kb()`, `mem_free_kb()`, `mem_buffers_kb()`, `mem_cached_kb()`,
            `mem_shmem_kb()`, `mem_slab_kb()`, `mem_slab_reclaimable_kb()`,
            `mem_slab_unreclaimable_kb()`, `mem_swap_kb()`, `mem_swap_free_kb()`, `mem_mapped_kb()`,
            `mem_vmalloc_used_kb()`, `mem_page_tables_kb()`, `mem_kernel_stack_kb()`,
            `mem_kreclaimable_kb()`, `mem_active_kb()`, `mem_inactive_kb()`, `mem_unevictable_kb()`,
            `mem_available_kb()`, `mem_active_anon_kb()`, `mem_inactive_anon_kb()`,
            `mem_active_file_kb()`, `mem_inactive_file_kb()`, `mem_cma_total_kb()`,
            `mem_cma_free_kb()`, `mem_swap_cached_kb()`, `mem_sec_page_tables_kb()`,
            `mem_percpu_kb()`.

#### Global System Functions
*   `ParseSizeToBytes(const std::string& str)`: Utility to parse strings like `"128KB"`, `"64MB"`,
    `"1GiB"` into bytes (case-insensitive, handles metric and binary units). Returns `std::nullopt`
    on failure.
*   `ReadVmallocInfo(const char* path = "/proc/vmallocinfo")`: Global overload of vmalloc parsing.
*   `ReadDmabufHeapPoolsSizeKb(uint64_t* size, const std::string& path)`:
    > [!WARNING]
    > **DEPRECATED**: DMA-BUF heap pools are no longer supported on Android 17+ (kernel 6.18+).
    > Applicable only to legacy kernels. Reads total pool size from sysfs.
*   `ReadPerProcessGpuMem(std::unordered_map<uint32_t, uint64_t>* out)`: Reads per-process GPU
    memory usage via BPF map (`/sys/fs/bpf/map_gpuMem_gpu_mem_total_map`),
    returning `pid -> memory_kb`.
*   `ReadProcessGpuUsageKb(uint32_t pid, uint32_t gpu_id, uint64_t* size)`: Reads GPU memory size
    allocated by a specific process for a specific GPU ID.
*   `ReadGpuTotalUsageKb(uint64_t* size)`: Reads global GPU memory usage across all processes.
*   `ReadDmabufHeapTotalExportedKb(uint64_t* size)`: Accumulates total exported DMA-BUFs
    using sysfs and BPF stats.
*   `ReadKernelCmaUsageKb(uint64_t* size, const std::string& path)`: Reads total CMA memory
    allocated by kernel drivers under `/sys/kernel/mm/cma/`.
*   `ReadSlabInfo(std::unordered_map<std::string, SlabCacheStats>* out, const std::string& path)`:
    Parses `/proc/slabinfo` (v2.1) to calculate memory usage per slab cache.

---

### 3. Per-Process Memory (`procmeminfo.h` / `procmeminfo.cpp`)

`ProcMemInfo` handles process-level memory parsing (maps, smaps, pagemaps).

#### `class ProcMemInfo`
*   **Static Methods**:
    *   `ResetWorkingSet(pid_t pid)`: Resets working set tracking by writing `1` to
        `/proc/<pid>/clear_refs`.
*   **Methods**:
    *   `Maps()`: Parses `/proc/<pid>/maps` to return the VMA list. Caches the result in `maps_`.
    *   `Usage()`: Returns the total `MemUsage` of the process. Parses `smaps_rollup` (or fallback
        `smaps`) to populate stats.
    *   `Wss()`: Calculates and returns the Working Set Size (WSS) MemUsage. Requires `get_wss =
        true` in constructor.
    *   `MapsWithPageIdle()`: Similar to `Maps()` but specifically populates working set using
        `CONFIG_IDLE_PAGE_TRACKING` sysfs interface. Returns empty if not supported.
    *   `MapsWithoutUsageStats()`: Parses maps but skips reading detailed VMA usage stats (extremely
        fast).
    *   `FillInVmaStats(Vma& vma, bool use_kb = false)`: Populates the `usage` stats for a single
        VMA (useful after calling `MapsWithoutUsageStats()`).
    *   `GetUsageStats(bool get_wss, bool use_pageidle = false, bool update_mem_usage = true)`:
        Populates usage stats for all VMAs in `maps_`.
    *   `Smaps(const std::string& path = "", bool collect_usage = false, bool
        collect_swap_offsets = false)`: Collects all VMAs from `/proc/<pid>/smaps` (or custom path).
        Fully populates every `struct Vma` (unlike `SmapsOrRollup`).
    *   `ForEachVma(const VmaCallback& callback, bool use_smaps = true)`: Parses maps/smaps and
        calls the callback for each VMA. Early-aborts if callback returns `false`.
    *   `ForEachVmaFromMaps(const VmaCallback& callback)`: Overload parsing only `/proc/<pid>/maps`.
    *   `ForEachVmaFromMaps(const VmaCallback& callback, std::string& mapsBuffer)`: Overload
        accepting a reusable buffer to store maps content, avoiding repeated string
        allocations in hot paths.
    *   `ForEachExistingVma(const VmaCallback& callback)`: Iterates over the cached `maps_` list
        without re-parsing procfs.
    *   `SmapsOrRollup(MemUsage* stats)`: Parses `/proc/<pid>/smaps_rollup` (or fallback `smaps`)
        to record PSS/private memory. Highly optimized for fast periodic PSS collection.
    *   `SmapsOrRollupPss(uint64_t* pss)`: Fast-path to extract *only* the PSS value of the process.
    *   `StatusVmRSS(uint64_t* rss)`: Reads VmRSS from `/proc/<pid>/status`. Cheap but less accurate
        than smaps.
    *   `SwapOffsets()`: Returns a list of swap offsets allocated to this process by
        parsing pagemap.
    *   `PageMap(const Vma& vma, std::vector<uint64_t>* pagemap)`: Reads `/proc/<pid>/pagemap` to
        map virtual addresses of the VMA to physical PFNs or swap offsets.

#### Global Per-Process Functions
*   `ForEachVmaFromFile(const std::string& path, const VmaCallback& callback, bool
    read_smaps_fields)`: Iterates over a custom maps/smaps formatted file.
*   `IsSmapsRollupSupported()`: Caches the support check of `/proc/self/smaps_rollup` in a static
    atomic variable to avoid redundant file access.
*   `SmapsOrRollupFromFile(const std::string& path, MemUsage* stats)`: Reads rollup stats from a
    custom smaps-formatted file.
*   `SmapsOrRollupPssFromFile(const std::string& path, uint64_t* pss)`: Reads PSS from a custom
    smaps-formatted file.
*   `StatusVmRSSFromFile(const std::string& path, uint64_t* rss)`: Reads VmRSS from a custom
    status-formatted file.
*   `Format GetFormat(std::string_view arg)`: Returns `Format::JSON`, `CSV`, `RAW` based
    on input string.
*   `EscapeCsvString(const std::string& raw)` / `EscapeJsonString(const std::string& raw)`: Escapes
    special characters for CSV/JSON serialization.

---

### 4. Per-Page Accounting (`pageacct.h` / `pageacct.cpp`)

`PageAcct` provides low-level physical page-frame (PFN) level accounting.

#### `class PageAcct` (Singleton)
*   **Static Methods**:
    *   `KernelHasPageIdle()`: Returns `true` if `/sys/kernel/mm/page_idle/bitmap` is readable and
        writable.
    *   `Instance()`: Retrieves the singleton instance.
*   **Methods**:
    *   `InitPageAcct(bool pageidle_enable = false)`: Opens `/proc/kpagecount` and
        `/proc/kpageflags`. Optionally opens the page idle bitmap.
    *   `PageFlags(uint64_t pfn, uint64_t* flags)`: Reads 64-bit flags from `/proc/kpageflags`.
    *   `PageMapCount(uint64_t pfn, uint64_t* mapcount)`: Reads map count (sharing count) from
        `/proc/kpagecount`.
    *   `IsPageIdle(uint64_t pfn)`: Returns `1` if page is idle, `0` if active, or negative on error.

#### Global Page Helpers
*   `page_present(uint64_t pagemap_val)`: Checks bit 63 (page present in RAM).
*   `page_swapped(uint64_t pagemap_val)`: Checks bit 62 (page swapped out).
*   `page_pfn(uint64_t pagemap_val)`: Extracts PFN (bits 54-0).

---

### 5. Android-Specific Heap Stats (`androidprocheaps.h` / `androidprocheaps.cpp`)

Provides Android-specific heap classification matching the framework's `Debug.getMemoryInfo()`.

*   **Data Structures**:
    *   `AndroidHeapStats`: Holds RSS, PSS, private/shared dirty/clean, and swap
        stats categorized by heap.
    *   `AndroidBitmapStats`: Holds total/unique bitmap counts and size in KB.
*   **Enums**: `HEAP_DALVIK`, `HEAP_NATIVE`, `HEAP_STACK`, `HEAP_GL_DEV`, `HEAP_ART`, etc.
*   **Global Functions**:
    *   `ExtractAndroidHeapStats(int pid, AndroidHeapStats* stats, bool* foundSwapPss,
        AndroidBitmapStats* bitmap_stats)`: Classifies process memory into the heaps enum. Also
        tracks Bitmap allocations by checking VMA name patterns (e.g., `/dev/ashmem/bitmap`,
        `/memfd:bitmap`) and utilizing inode matching for unique bitmap size calculation.
    *   `ExtractAndroidHeapStatsFromFile(const std::string& path, AndroidHeapStats* stats, bool*
        foundSwapPss, AndroidBitmapStats* bitmap_stats)`: Same as above, but parses a custom smaps file.

---

### 6. `kernel_page_size.h`

*   `kernel_page_size()`: Static inline function. Parses `/proc/self/smaps` to find the
    `KernelPageSize:` field.
    > [!NOTE]
    > Essential for 16KB page size emulation on 4KB x86_64 kernels (emulators). Guest userspace
    > operates on 16KB virtual pages, but the host/underlying kernel operates on 4KB pages.

---

## Linux Kernel APIs Reference

`libmeminfo` parses several Linux kernel interfaces:
*   `/proc/meminfo`: Global memory counters (key-value text format).
*   `/proc/vmallocinfo`: Vmalloc allocations. The library parses `pages=N` to
    calculate physical mapped size.
*   `/proc/slabinfo`: Cache memory info (requires v2.1). Uses `pagesperslab` (5th field) and `num_slabs`
    (14th field) to calculate slab size.
*   `/proc/<pid>/maps`: VMA boundaries, flags, offsets, and names.
*   `/proc/<pid>/smaps`: Detailed VMA statistics.
*   `/proc/<pid>/smaps_rollup`: Sum of smaps fields for the entire process. Reading this is `O(1)`
    compared to `O(N)` for parsing smaps (drastically faster).
*   `/proc/<pid>/pagemap`: Binary 64-bit entries mapping virtual pages to physical PFNs or swap offsets.
*   `/proc/kpagecount`: 64-bit map count per PFN.
*   `/proc/kpageflags`: 64-bit flags per PFN (e.g., `KPF_DIRTY`, `KPF_THP`).
*   `/sys/kernel/mm/page_idle/bitmap`: Buddy-system page idle tracking bitmap.

---

## Critical Code Paths & Design Decisions

1.  **Pagemap Caching in `ProcMemInfo::ReadVmaStats`**:
    Reading `/proc/<pid>/pagemap` page-by-page is extremely slow due to system call overhead.
    `libmeminfo` optimizes this by reading pagemap entries in chunks of `kMaxPages = 2048` entries (16
    KB reads) using `pread64`. This drastically reduces the number of read operations.
2.  **Working Set Size (WSS) Calculation**:
    WSS represents the amount of memory dynamically used by a process.
    *   If page idle tracking is enabled (and supported), it uses `/sys/kernel/mm/page_idle/bitmap`.
        It reads the idle status, and immediately marks the page idle again.
    *   If not supported, it falls back to checking the `KPF_REFERENCED` flag in `/proc/kpageflags`.
3.  **`smaps_rollup` Detection**:
    `IsSmapsRollupSupported()` caches the result of the support check in a static atomic variable
    (`g_rollup_support`) to avoid repeatedly calling `access("/proc/self/smaps_rollup", ...)` which can
    be costly in hot paths.
4.  **Emulated Page Size Handling**:
    In `pageacct.cpp`, `is_page_size_emulated()` checks if the page size is not 4096 on x86_64. This is
    for Android emulators running on hosts with different page sizes (e.g., 16KB). In this mode, direct
    physical page access via `kpagecount`/`kpageflags` is mocked because the guest PFNs do not directly
    map to host physical pages in a way that `PageAcct` can reliably query.

---

## Unit Test Suite Reference

The unit test suite contains **72 tests** in `libmeminfo_test.cpp`. They verify correct parsing, edge
cases, error logging, and optimizations.

### 1. `PageAcct` Tests (PFN Accounting)
*   `PageFlags`: Verifies that physical page flags can be successfully read. Requires root access (or
    skipped).

### 2. `ProcMemInfo` Tests (Per-Process Memory)
*   `TestWorkingTestReset`: Verifies that resetting the working set via `ResetWorkingSet` works.
*   `UsageEmpty` / `MapsUsageEmpty`: Verifies `MemUsage` fields are zeroed for empty/invalid pids.
*   `MapsNotEmpty` / `MapsUsageNotEmpty`: Verifies that calling `Maps()` on a live process returns
    valid VMAs and successfully populates their `usage` stats.
*   `MapsUsageFillInLater` / `MapsUsageFillInAll`: Validates the fast-path `MapsWithoutUsageStats()`
    and subsequent selective population via `FillInVmaStats()` or `GetUsageStats()`.
*   `MapsWithPageIdle`: Tests WSS collection using page idle tracking.
*   `PageMapPresent`: Verifies pagemap PFN translation for a valid memory mapping.
*   `WssEmpty`: Verifies empty WSS stats on invalid setups.
*   `SwapOffsetsEmpty`: Verifies empty swap offset lists on non-swapped memory.
*   `IsSmapsSupportedTest`: Verifies that `IsSmapsRollupSupported()` completes successfully.
*   `SmapsOrRollupTest` / `SmapsOrRollupSmapsTest`: Verifies that `SmapsOrRollup` correctly parses
    pss/rss on a live process using either `smaps_rollup` or `smaps` fallback.
*   `SmapsOrRollupPssRollupTest` / `SmapsOrRollupPssSmapsTest`: Validates the PSS-only fast path
    `SmapsOrRollupPss()`.
*   `StatusVmRSSTest`: Verifies that `StatusVmRSS` correctly extracts RSS from `/proc/<pid>/status`.
*   `StatusVmRSSBogusFileTest`: Verifies error handling when status file is malformed.
*   `ParseSizeToBytes_Valid` / `ParseSizeToBytes_Invalid`: Verifies parsing of kernel size strings
    (e.g., "10KB", "1KiB", "1GiB") into bytes, including boundary cases.
*   `ForEachVmaFromMapsTest`: Verifies maps parsing callback is successfully executed.
*   `ForEachExistingVmaTest`: Verifies that iterating over already cached VMAs works and matches
    parsed maps.
*   `ForEachVmaFromFile_SmapsTest` / `ForEachVmaFromFile_MapsTest`: Validates custom file parsing
    for maps and smaps formats.
*   `SmapsReturnTest`: Verifies that `Smaps()` returns a non-empty list of VMAs.
*   `SmapsTest`: Comprehensive validation of `Smaps()` parsing fields (start, end, offset, name,
    inode) against a stashed `proc/651/smaps` test file.
*   `SmapsPopulatesUsageTest`: Verifies that `Smaps()` correctly accumulates
    total `MemUsage` during collection.
*   `SmapsOrRollupMemberTest`:
    > [!NOTE]
    > This test is primarily run to ensure code coverage for the `SmapsOrRollup` path on a live
    > process. Detailed value verification is handled by other tests.
*   `SmapsOrRollupPssMemberTest` / `StatusVmRSSMemberTest`: Verifies `SmapsOrRollupPss()` and
    `StatusVmRSS()` succeed on a live process.
*   `ForEachVmaFromMapsBufferTest`: Verifies the reusable buffer overload of `ForEachVmaFromMaps`
    works and doesn't corrupt results.
*   `SmapsSwapOffsetCollectionTest`: Verifies swap offset collection works under `Smaps()` when
    enabled. Requires root.
*   `SmapsEarlyReturnTest`:
    > [!IMPORTANT]
    > **Caching Verification**: Captures the results of sequential `Smaps` calls as const
    > references and asserts they point to the exact same memory address (`EXPECT_EQ(&vmas1, &vmas2)`),
    > proving the cached `maps_` is returned without re-reading.
*   `ForEachExistingVmaErrorTest`: Verifies that `ForEachExistingVma` fails immediately if `maps_`
    cache is empty.
*   `FromFileInvalidPathTest`: Verifies standalone `*FromFile` functions fail on non-existent paths.
*   `InvalidPidErrorTest`: Verifies all `ProcMemInfo` methods fail gracefully (return empty/false)
    when initialized with `pid = -1`.
*   `ForEachVmaFromFileErrorTest`: Verifies `ForEachVmaFromFile` early-aborts and returns `false` if
    the callback returns `false` or if the file is malformed.
*   `WssTest`: Verifies `Wss()` returns non-empty stats on a live process.
*   `SmapsErrorTest`: Verifies `Smaps()` fails on invalid PIDs and non-existent files.
*   `PreadErrorTest`:
    > [!NOTE]
    > Uses an invalid VMA address `0x7fffffffffff0000` (unmapped high userspace address) to verify
    > that `FillInVmaStats()` (which uses `pread64` on pagemap) fails gracefully.
*   `PageMapPreadErrorTest`:
    > [!NOTE]
    > Verifies that `PageMap()` fails gracefully when trying to parse pagemap for the unmapped VMA
    > `0x7fffffffffff0000`.

### 3. `SysMemInfo` Tests (System-Wide Memory)
*   `TestSysMemInfoFile`: Parses a custom `/proc/meminfo` test file and verifies all getters return
    the exact expected values in KB.
*   `TestEmptyFile`: Verifies `SysMemInfo` returns `0` for all fields on empty files.
*   `TestZramCompacted` / `TestZramTotal` / `TestZramWithTags` / `TestZramGlobal`: Verifies correct
    parsing of Zram sysfs files (`mm_stat` and `mem_used_total`) under different mock structures and
    global sysfs redirection.
*   `TestReadVmallocInfoDefaultPath`: Verifies global procfs redirection during `ReadVmallocInfo`
    parsing.
*   `TestVmallocInfoNoMemory` / `TestVmallocInfoKernel` / `TestVmallocInfoModule` /
    `TestVmallocInfoAll`: Validates `/proc/vmallocinfo` parsing under different allocation types.
*   `TestReadGpuTotalUsageKb`: Verifies global GPU usage reading from BPF maps.
*   `TestReadDmaBufHeapPoolsSizeKb`: Verifies reading heap pool size from sysfs.
*   `TestReadSlabInfo` / `TestReadSlabInfoBadVersion` / `TestReadSlabInfoDuplicateSlabs` /
    `TestReadSlabInfoEmptyFile` / `TestReadSlabInfoMalformedHeader` / `TestReadSlabInfoOnlyHeader`:
    Exhaustive validation of `/proc/slabinfo` (v2.1) parsing, checking edge cases, duplicate slabs,
    and various malformed header structures.

### 4. `AndroidProcHeaps` & `AndroidProcessHeaps` Tests (Android Heaps)
*   `ExtractAndroidHeapStatsTest`: Verifies heap stats classification succeeds on live process.
*   `ExtractAndroidHeapStatsFromFileTest`: Comprehensive validation of heap classification (Dalvik,
    Native, Stack, SO, Dex, Art, etc.) against a mock smaps file.
*   `TestExtractAndroidBitmapStats`: Verifies Bitmap memory tracking and unique bitmap size matching via
    inode checks from a mock smaps file.

### 5. `DmabufHeapStats` & `CmaSysfsStats` Tests
*   `TestDmabufHeapTotalExportedKb`: Verifies reading exported DMA-BUFs size.
*   `TestReadKernelCmaUsageKb`: Verifies reading CMA kernel allocations from mock sysfs path.

---

## Development Guidelines & Session Defaults

The following rules must be followed during the development session:

1.  **`ANDROID_ROOT` Environment Variable**:
    *   The `ANDROID_ROOT` directory is always located at `../../../` relative to the
        `libmeminfo` directory.
    *   The agent must dynamically resolve this relative path to its absolute path in the
        current environment (e.g., by resolving `$(pwd)/../../../` from the `libmeminfo` root).
    *   Always set the resolved absolute `ANDROID_ROOT` in the environment when initiating
        any Android build.
2.  **Commit Requirements**:
    *   All commits must include Gerrit `Change-Id` trailers. Use the `gerrit` tool or
        appropriate git hooks to ensure this.
3.  **Lunch Target**:
    *   Every time an agent reads `AGENT.md` or `GEMINI.md`, it must prompt the user to
        specify the "lunch target" to be used for subsequent builds and tests.
4.  **Test Execution & Devices**:
    *   Every time an agent reads `AGENT.md` or `GEMINI.md`, it must prompt the user to
        specify the ADB device serial number to be used for subsequent test runs.
5.  **Markdown Formatting**:
    *   All markdown files generated by the agent must follow standard markdown formatting
        rules and should be wrapped to approximately 100 columns in width.
6.  **Code Formatting & Commits**:
    *   Always run `git-clang-format` (or equivalent selective formatting tools) to format
        **only** the modified or added lines of code for each commit.
    *   Do **not** run `clang-format` on entire files if it introduces unrelated formatting
        changes to untouched pre-existing code.
    *   Each commit must be strictly limited to the functional changes under development,
        with zero unrelated formatting pollution.
7.  **Documentation Maintenance**:
    *   Anytime code modifications are done in this project, `AGENT.md` **must** be updated
        to reflect the code changes and ensure the documentation remains fully up-to-date
        with the current state of the `libmeminfo` code, APIs, and test suite.
8.  **Host-Side Testing Requirement**:
    *   All new features, bug fixes, and core library modifications **must** be
        accompanied by valid host-side tests (`cc_test_host`) to ensure
        execution portability across both Android device and Linux host runners.
    *   Any newly added tests must be integrated into `libmeminfo_host_test` in
        `tests/Android.bp` and validated using `atest libmeminfo_host_test`.
    *   Ensure that tests utilize mocked system paths (via `set_procfs_dir()`,
        `set_sysfs_dir()`) and stashed data (`testdata/`) where appropriate,
        fully avoiding live device dependencies.

----------------------------------------------------------------------------------------------------

### On-Device Regression Verification (Frozen Snapshot Strategy)

When modifying the core memory parsing logic in `libmeminfo` (e.g., changes to `/proc` or `/sys`
parsing in `procmeminfo.cpp`, `sysmeminfo.cpp`, `pageacct.cpp`, `androidprocheaps.cpp`), you must
verify the changes on a live device (or emulator) to ensure zero regression.

Because live system metrics fluctuate continuously, comparing the output of a system tool against a
newly built tool on live paths will produce diffs due to natural memory fluctuations, not library
bugs. To prevent this, you must use a **Frozen Snapshot Verification** strategy.

#### 1. Target Resolution
Before executing the verification, resolve the target device product name (used to locate build
artifacts):
```bash
source build/envsetup.sh
# Select your lunch target (e.g., cf_x86_64_phone-trunk_staging-userdebug)
lunch <target>
# Print target product directory name (e.g., vsoc_x86_64)
get_build_var TARGET_DEVICE
```
We will refer to this variable as `<TARGET_DEVICE>` below.

#### 2. Process-Level Verification (e.g. showmap)
For tools that support reading from custom files (like `showmap -f`):

1.  **Dump a Frozen Snapshot**:
    Find the PID of a stable target process (e.g. `surfaceflinger` or `system_server`):
    ```bash
    adb shell pidof surfaceflinger
    ```
    Dump its smaps to a temporary location on the device:
    ```bash
    adb shell cat /proc/<PID>/smaps > /data/local/tmp/frozen.smaps
    ```

2.  **Run the Baseline**:
    Run the pre-existing system tool on the frozen file. This baseline tool links against the
    system's pre-installed `libmeminfo.so`:
    ```bash
    adb shell "showmap -f /data/local/tmp/frozen.smaps" > /tmp/baseline_output.txt
    ```

3.  **Build and Push the Modified Library**:
    Build `libmeminfo` and the tool binary:
    ```bash
    m libmeminfo libsmapinfo showmap
    ```
    Push the new libraries and the tool binary to a temporary directory on the device:
    ```bash
    adb push out/target/product/<TARGET_DEVICE>/system/lib64/libmeminfo.so /data/local/tmp/
    adb push out/target/product/<TARGET_DEVICE>/system/lib64/libsmapinfo.so /data/local/tmp/
    adb push out/target/product/<TARGET_DEVICE>/system/bin/showmap /data/local/tmp/showmap2
    ```

4.  **Run the Modified Tool**:
    Run the newly built tool on the frozen snapshot, forcing it to use the new libraries via
    `LD_LIBRARY_PATH`:
    ```bash
    adb shell "LD_LIBRARY_PATH=/data/local/tmp /data/local/tmp/showmap2 -f /data/local/tmp/frozen.smaps" > /tmp/new_output.txt
    ```

5.  **Compare Outputs**:
    Diff the baseline and new outputs:
    ```bash
    diff -u /tmp/baseline_output.txt /tmp/new_output.txt
    ```
    The diff **must be completely empty**. Any differences indicate a regression or unintended
    functional change in the library parsing logic.

#### 3. System-Wide Verification (e.g. procrank, procmem)
For tools that do not support reading from custom files via CLI options:

1.  **Live Run Comparison**:
    Since we cannot easily freeze system-wide `/proc/meminfo` or `/proc/<pid>/maps` globally for system
    binaries, run both the baseline and new tool in rapid succession on the live system and compare
    outputs.
    Build and push the new tool:
    ```bash
    m procrank
    adb push out/target/product/<TARGET_DEVICE>/system/bin/procrank /data/local/tmp/procrank2
    ```
    Execute and compare:
    ```bash
    adb shell "procrank" > /tmp/procrank_baseline.txt
    adb shell "LD_LIBRARY_PATH=/data/local/tmp /data/local/tmp/procrank2" > /tmp/procrank_new.txt
    diff -u /tmp/procrank_baseline.txt /tmp/procrank_new.txt
    ```
    *Note*: Expect minor diffs in memory values (RSS/PSS) for rapidly fluctuating processes, but the
    overall output structure, column layouts, and stable PIDs must match.

2.  **Automated Offline Verification**:
    To guarantee 100% regression-free parsing for these tools on static data, you must run the
    offline unit test suite:
    ```bash
    atest libmeminfo_test
    ```
    The `smapinfo_tools_test.cpp` file contains offline tests for all tools (`procrank`, `procmem`,
    `librank`, `wsstop`) that mock the entire `/proc` and `/sys` filesystems using stashed database
    paths (via `set_procfs_dir()` / `set_sysfs_dir()`), ensuring exact calculation match.

----------------------------------------------------------------------------------------------------

## Test Suite Execution Instructions

Agents and developers can execute the `libmeminfo` test suite on both the host
workstation and target Android devices using either the automated `atest`
harness or raw manual Soong/ADB workflows.

### 1. Host-Side Testing (`libmeminfo_host_test`)

Host tests execute entirely offline on the local Linux workstation using stashed
synthetic mock data, bypassing device flashing and ADB overhead.

#### With `atest` Harness (Recommended)
```bash
# Execute the entire host test suite
atest libmeminfo_host_test
```

#### Without `atest` Harness (Manual Soong Execution)
```bash
# Sourced from project root
source build/envsetup.sh && lunch aosp_arm64-trunk_staging-eng

# Build the host test binary explicitly
m libmeminfo_host_test

# Execute the locally compiled native test binary
./out/host/linux-x86/nativetest64/libmeminfo_host_test/libmeminfo_host_test
```

### 2. Device-Side Testing (`libmeminfo_test`)

Device tests validate live kernel parsing routines and `/proc` interactions
directly on an active Android physical device or Cuttlefish emulator. Requires
root access (`adb root`).

#### With `atest` Harness (Recommended)
```bash
# Execute on the default connected ADB device
atest libmeminfo_test
```

#### Without `atest` Harness (Manual Push & Run)
```bash
# Sourced from project root
source build/envsetup.sh && lunch <target_device_combo>

# Build the device test binary explicitly
m libmeminfo_test

# Push the test binary and mock data to the device
adb root
adb remount
adb sync data

# Execute the test explicitly on the target device
adb shell /data/nativetest64/libmeminfo_test/libmeminfo_test
```

