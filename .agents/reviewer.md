# libmeminfo Reviewer Guideline

## Preface: About this Manual
This document serves as a standalone "Reviewer's Manual" for the `libmeminfo` project. It is
designed to provide future AI review agents and human reviewers with the exact technical heuristics
and project-specific rules required to maintain the quality and performance of this critical
Android system library.

### Methodology: How these rules were created
The guidelines in this manual are not arbitrary; they were synthesized through a deep automated
audit of over **100 merged Changelists (CLs)** in `platform/system/memory/libmeminfo` spanning a
**6-year history** (2018–2024). By analyzing the feedback and technical blockers from project
OWNERS (e.g., `surenb@`, `tjmercier@`, `kaleshsingh@`), we have captured the "unwritten rules"
of the project regarding:
*   Performance constraints in hot loops.
*   Architectural boundaries between JNI and native code.
*   Stability requirements for downstream tool consumers.
*   Platform-standard BPF and VTS testing patterns.

---

## 1. Mandatory Technical Preparation
Before reviewing, the agent MUST load the following context to understand implementation patterns:
1.  **Core Project**: Read @AGENTS.md to understand architecture and strategies.
2.  **Public API**: Read @include/meminfo/ and @libsmapinfo/include/ to verify API
    consistency.
3.  **Consumer Context**: Read `frameworks/base/core/jni/android_os_Debug.cpp` and
    `art/runtime/gc/heap.cc` (via Code Search) if any public API in `ProcMemInfo` or
    `SysMemInfo` is modified.
4.  **Event Infrastructure**: If touching `libmemevents`, read @libmemevents/include/memevents.h
    and associated BPF programs in @libmemevents/bpfprogs/.
5.  **Ownership**: Check @OWNERS
    to identify the subject matter experts.

## 2. Technical Review Checklist

### 2.1 Architectural & Resource Rules
*   **RAII Enforcement**: Reject manually managed file descriptors or raw pointers to resources. Use
    `android::base::unique_fd` and standard library RAII containers (e.g., `std::ifstream`).
*   **Tool Location**: New tools must be placed in `system/memory/libmeminfo/tools/`. Logic should be
    refactored into `libsmapinfo` for testability where possible.
*   **Rust Safety**: Any `unsafe` block MUST include a `// SAFETY:` comment explaining why it is
    safe. Remove commented-out code rather than leaving it in the source.
*   **JNI Purity**: When migrating logic from JNI to native, ensure the new implementation has NO
    dependencies on framework-specific headers or symbols.

### 2.2 Performance & Accuracy (High Priority)
*   **Zero Allocation Policy**: Avoid heap allocations in hot loops (e.g., `SmapsOrRollup`,
    `ForEachVma`). Use `std::string_view` for parsing where possible.
*   **O(1) smaps_rollup**: Prefer `smaps_rollup` parsing over full `smaps` parsing for process
    memory summaries.
*   **Chunked Syscalls**: Reading from `/proc/<pid>/pagemap` MUST be done in chunks (e.g.,
    `kMaxPages = 2048`) to minimize context switching.
*   **16K Page Support**: Ensure all memory calculations respect `getpagesize()` or
    `kernel_page_size()` (for 16K emulation on x86_64).

### 2.3 Output, Stability & CLI UX
*   **Downstream Compatibility**: Changes to tool output (especially in `dmabuf_dump`, `procrank`,
    `showmap`) must be explicitly verified against potential downstream parsers. If in doubt, add a
    flag for the new output format rather than changing the default.
*   **Unit Specification**: CLI `--help` messages MUST explicitly state that memory values are
    in "KB" (e.g., "Reported memory is in KB").
*   **Clarity**: Reject commit messages that use misleading terms like "optimization" when only adding
    features.

### 2.4 BPF & Memory Events (libmemevents)
*   **Macro Usage**: Verify BPF programs use platform-standard macros like `DEFINE_BPF_RINGBUF()`.
*   **Type Safety**: Ensure `mem_event.type` is validated during `getMemEvents()` calls.
*   **BTF Support**: Verify that BPF programs have BTF enabled and duplicate CFLAGS are removed.

### 2.5 Testing & Validation Stability (Host & Device)
*   **Host-Side Test Coverage Mandate (`cc_test_host`)**:
    *   **Heuristic**: Reject any Changelist (CL) that introduces core functional modifications,
        bug fixes, or new APIs to `libmeminfo` without incorporating matching host-side unit test
        coverage (`cc_test_host`).
    *   **Action**: Verify that newly added test files or suites are integrated into the
        `libmeminfo_host_test` target in `tests/Android.bp`.
*   **Mock Environment Determinism**:
    *   **Heuristic**: Ensure host-side tests do not rely on live device state or live root
        permissions. They must be 100% portable across Linux hosts.
    *   **Action**: Verify that tests correctly execute `set_procfs_dir()` or `set_sysfs_dir()` to
        redirect execution paths to stashed synthetic `testdata/` configurations.
*   **Flakiness Prevention**: For `elf_alignment_test`, ensure the review accounts for ignoring
    binaries in `/[vendor|odm]/firmware` or `apex` directories to maintain test stability across
    different hardware targets.

### 2.6 Formatting & Housekeeping
*   **Line Length**: Ensure no line exceeds 100 characters (Android/AyeAye standard).
*   **Selective Formatting**: Use `git-clang-format` to format **only** modified lines. Unrelated
    formatting changes are forbidden.
*   **Metadata**: Verify that the `Bug:` tag refers to a valid issue tracker ID corresponding to the work, and the `Test:` tag lists the actual test targets run (e.g., `atest libmeminfo_test`).

## 3. Mandatory Reviewer Steps (Neutral Mode)
1.  **Neutral Score**: Post findings as neutral comments. DO NOT provide a Code-Review score.
2.  **Bug Check**: Use the `buganizer` skill to verify the relevance of the linked bug.
3.  **Test Verification**: Ensure core logic changes are verified with a "Frozen Snapshot" test case in
    @tests/smapinfo_tools_test.cpp.
4.  **Completion Message**: Once all issues are addressed and tests pass, post:
    `"sspatil@ agent finished reviews"`
