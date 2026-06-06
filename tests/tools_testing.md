# Implementation Plan: Deterministic Testing Suite for libmeminfo Tools

## Goal Description

Introduce native off-device (offline) testing support to run verification on the host machine and verify the calculation accuracy and
format outputs (CSV, JSON, RAW) of all native `libmeminfo` memory tools
(`librank`, `procmem`, `procrank`, `showmap`, `wsstop`, `bugreport_procdump`)
deterministically across three atomic commits:

*   **Commit 1 (Infrastructure)**: Introduce the configurable procfs base path
    (`set_procfs_dir` / `get_procfs_dir`) to core `libmeminfo` to redirect path
    queries, keeping defaults mapped to `"/proc"`.
*   **Commit 2 (Mock Testing Baseline)**: Redirect path queries inside
    `libsmapinfo` and introduce the offline verification test cases in
    `tests/smapinfo_tools_test.cpp` for all tools **except `procmem` and
    `wsstop`**, with zero changes to `tools/` or other code.
*   **Commit 3 (Tools Refactoring and Completion)**: Refactor `procmem.cpp` and
    `wsstop.cpp` entry loops into testable helper functions in `libsmapinfo/`
    and append their offline test cases.

--------------------------------------------------------------------------------

## Proposed Changes

### Commit 1: Expose Configurable Procfs Path Infrastructure [libmeminfo]

#### [MODIFY] include/meminfo/procmeminfo.h

-   Declare the global helpers `set_procfs_dir()` and `get_procfs_dir()` inside
    namespace `android::meminfo`.

#### [MODIFY] procmeminfo.cpp

-   Implement `set_procfs_dir` and `get_procfs_dir` defaulting to `"/proc"`.
-   Update all hardcoded `/proc/%d` path constructions to respect
    `get_procfs_dir()`.
-   Respect configurable procfs in `IsSmapsRollupSupported()`.

#### [MODIFY] pageacct.cpp

-   Redirect `/proc/kpagecount` and `/proc/kpageflags` to respect
    `get_procfs_dir()`.

#### [MODIFY] androidprocheaps.cpp

-   Redirect `/proc/%d/smaps` path construction to respect `get_procfs_dir()`.

--------------------------------------------------------------------------------

### Commit 2: Mock Testing Baseline (Except `procmem` and `wsstop`) [libsmapinfo/tests]

#### [MODIFY] libsmapinfo/smapinfo.cpp

-   Expose configurable procfs path in `opendir()` directory query inside
    `get_all_pids()`.
-   Respect configurable base path in VMA proc folder check `access()`.

#### [MODIFY] libsmapinfo/processrecord.cpp

-   Respect configurable base path in `cmdline`, `comm`, and `oom_score_adj`
    readers.

#### [NEW] tests/smapinfo_tools_test.cpp

-   Create the standalone `SmapinfoToolsTest` test fixture using stashed
    cuttlefish `testdata`.
-   Add `TestProcrankDefault`, `TestProcrankSortUss`, `TestLibrankDefault`, and
    `TestShowmapDefault` test cases.
-   **Exclude** all `procmem` and `wsstop` test cases.

#### [MODIFY] Android.bp

-   Link the new test file `tests/smapinfo_tools_test.cpp` to `libmeminfo_test`
    native compilation.

--------------------------------------------------------------------------------

### Commit 3: Refactor and Test `procmem` and `wsstop` [tools/libsmapinfo]

#### [NEW] libsmapinfo/procmem.cpp

-   Relocate the stdout/stderr loops of `tools/procmem.cpp` to `libsmapinfo` as
    namespace helper: `bool run_procmem(...)`

#### [NEW] libsmapinfo/wsstop.cpp

-   Relocate the stdout/stderr loops of `tools/wsstop.cpp` to `libsmapinfo` as
    namespace helper: `bool run_wsstop(...)`

#### [MODIFY] libsmapinfo/include/smapinfo.h

-   Export `run_procmem` and `run_wsstop` namespace helpers.

#### [MODIFY] libsmapinfo/Android.bp

-   Compile the new `procmem.cpp` and `wsstop.cpp` source files inside
    `libsmapinfo` static target.

#### [MODIFY] tools/Android.bp

-   Compile `procmem` and `wsstop` binaries by linking to static helper entries.

#### [MODIFY] tools/procmem.cpp

-   Strip printing loops and forward arguments to `run_procmem()`.

#### [MODIFY] tools/wsstop.cpp

-   Strip printing loops and forward arguments to `run_wsstop()`.

#### [MODIFY] tests/smapinfo_tools_test.cpp

-   Append `TestProcmemDefault` and `TestWsstopDefault` test cases to
    `SmapinfoToolsTest` fixture.

--------------------------------------------------------------------------------

## Verification Plan

### Automated Tests

To verify that the offline testing suite compiles and executes cleanly on the
target device, follow the standard AOSP native test execution steps.

#### Step 1: Initialize build environment and compile targets

```bash
source build/envsetup.sh
lunch cf_x86_64_phone-trunk_staging-userdebug
m libmeminfo libmeminfo_test libmeminfo_benchmark
```

#### Step 2: Sync compiled binaries and resources to virtual device

```bash
adb -s <device_serial> push out/target/product/vsoc_x86_64/data/nativetest64/libmeminfo_test /data/nativetest64/
```

#### Step 3: Execute full tools testing suite

```bash
adb -s <device_serial> shell /data/nativetest64/libmeminfo_test/libmeminfo_test
```

Ensure all 56 tools test cases execute and pass cleanly.

### Manual Verification

-   No manual verification required; the automated testing suite validates
    formatting outputs and memory calculation accuracy comprehensively.
