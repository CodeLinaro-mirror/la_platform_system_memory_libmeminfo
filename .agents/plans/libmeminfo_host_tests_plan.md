# Reusable Roadmap: Enabling Native Linux Host-Side Tests in `libmeminfo`

This canonical document captures the end-to-end strategy, algorithmic heuristics, and critical
steering decisions required to implement unified host-side unit testing (`cc_test_host`) for the
`libmeminfo` project (or highly analogous Android native C++ system libraries).

## 1. Core Architectural Philosophy

The overarching goal is to achieve **100% test source file reuse** between Android device runners
and unprivileged Linux host CI workstations. Pure mocking strategies are inherently brittle and
provide insufficient regression protection. Instead, host-side validation must execute **live Linux
processes** wherever possible, falling back to deterministic stashed mocks only when operations
strictly demand Android device-exclusive capabilities.

### Critical User Steers & Behavioral Course Corrections
*   **Rejection of Pure Mocking**: Initial agent proposals to completely mock all process and file
    states were rejected. The user mandated that since the Linux host is also running live Linux
    processes, any test interacting with standard process mappings (e.g., `/proc/self/*`) must
    execute live on the host runner.
*   **Precise Root-Only Filtering**: The user corrected the agent's broad test skipping proposals.
    Only test cases that explicitly require Linux `CAP_SYS_ADMIN` root access (such as reading
    `/proc/<pid>/pagemap` or `/sys/kernel/mm/page_idle/bitmap`) may be skipped on unprivileged
    host CI runners.
*   **Strict Rationale Transparency**: Every skipped test must embed a precise, single-sentence
    rationale in the code (via `GTEST_SKIP()`) explaining exactly which OS syscall or permissions
    boundary blocked execution.
*   **Exhaustive System Mocking**: The user challenged the agent when host test cases (such as
    `run_procrank()`) failed due to external dependencies. Agents must systematically redirect both
    `procfs` and `sysfs` traversal paths to guarantee 100% deterministic output matching across
    non-standard Linux host runners.

## 2. Onboarding Phases & Implementation Steps

### Phase 1: Build Target & Dependency Unification
1.  **Library Host Support**: Ensure the primary library targets (`cc_library`,
    `cc_library_static`, etc.) in `/Android.bp` explicitly declare `host_supported: true`. Verify
    all downstream third-party dependencies are cross-platform compatible.
2.  **Unified Test Suite Target**: Create a self-contained `cc_test_host` target (e.g.,
    `libmeminfo_host_test`) in `tests/Android.bp`.
    *   **Mandate**: Share the exact same `srcs`, `static_libs`, `shared_libs`, and `data` (mock
        files) as the device `cc_test` target.
    *   **Presubmit Enrollment**: Configure `test_options: { unit_test: true }` to automatically
        enroll the host test binary in AOSP's global automated pre-upload verification pipelines.

### Phase 2: Resolving Compile & Runtime Platform Incompatibilities
1.  **Platform Header Isolation**: Audit source files for Android-exclusive Bionic platform headers
    (e.g., `<android/api-level.h>`). Wrap any platform-specific includes or API invocations in
    explicit preprocessor boundaries (`#ifdef __ANDROID__`).
2.  **Kernel Feature Skips**: For test suites validating Android-exclusive kernel interfaces (such
    as BPF memory tracing maps in `GpuMemTest`), inject class-level or suite-level runtime blocks:
    ```cpp
    #ifndef __ANDROID__
        GTEST_SKIP() << "BPF GPU memory tracking maps are exclusive to Android platform kernel";
    #endif
    ```
3.  **Unprivileged Host CI Skips**: For test cases that perform raw physical page frame translation,
    working set determinations, or page map reading, inject dynamic user ID checks directly at the
    start of the test execution block:
    ```cpp
    if (getuid() != 0) {
        GTEST_SKIP() << "Reading the live kernel pagemap to calculate physical usage demands root";
    }
    ```

### Phase 3: System Traversal Determinism (The ZRAM Case Study)
When offline mock tools or fixtures are verified against stashed Cuttlefish databases (e.g.,
`tests/testdata/`), ensure the execution setup perfectly isolates the test from the host
workstation's live OS state.
*   **The Pitfall**: In `SmapinfoToolsTest`, `/proc` was correctly redirected via
    `set_procfs_dir()`, but `/sys` was omitted. When `run_procrank()` inspected the system, it read
    from the host runner's live `/sys`, concluded ZRAM was missing, and altered its column output
    format, completely breaking the strict `ParseProcrankOutput()` regex parser.
*   **The Canonical Resolution**: Always redirect both `/proc` and `/sys` base paths in test setup
    fixtures to ensure absolute calculation matching:
    ```cpp
    original_procfs_ = android::meminfo::get_procfs_dir();
    android::meminfo::set_procfs_dir(dest_proc);

    original_sysfs_ = android::meminfo::get_sysfs_dir();
    android::meminfo::set_sysfs_dir(src_testdata + "/sys");
    ```

## 3. Maintenance & Reviewer Manuals
1.  **Agent Development Manual (`AGENTS.md`)**: Maintain explicit, top-level instructions for
    executing both host-side (`atest libmeminfo_host_test` or manual Soong `./out/host/...`) and
    device-side verification suites.
2.  **Reviewer Guardrails (`reviewer.md`)**: Mandate that future reviewers reject Changelists that
    introduce code logic alterations or brand new public APIs without adding corresponding,
    live-executable host unit tests.

## 4. Column Width & Formatting Rules
All descriptive text in documentation, guidelines, and plan roadmaps must be rigorously structured,
visually clean, and strictly wrapped to an approximate **100 column width constraint**.
