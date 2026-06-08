# Autonomous Code Coverage Plan for sysmeminfo.cpp

This document outlines the continuous, autonomous loop plan designed to achieve
100% code coverage for [sysmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/sysmeminfo.cpp)
within the `system/memory/libmeminfo/` directory, or rigorously categorize and
document any unreached code as impossible to reach.

---

## Assumptions & Prerequisites

1.  **Environment Initialization**: The Android build environment must be
    explicitly initialized in any non-interactive shell session prior to
    invoking build or test commands. Set the `ANDROID_ROOT` environment variable
    to the root of the Android source tree. All build and test commands must be
    executed from the Android source tree root at `$ANDROID_ROOT`:
    ```bash
    cd $ANDROID_ROOT
    source build/envsetup.sh
    lunch <LUNCH_TARGET>
    ```
2.  **Build Target**: The Android tree is fully built for the specified `<LUNCH_TARGET>`.
3.  **Device Execution**: Assume a target device (or emulator) is already
    actively running and accessible via `adb root`. The environment variable `ANDROID_SERIAL`
    must be set to the target device's serial number.
4.  **Gerrit Commit Msg Hook**: Ensure that the Gerrit `commit-msg` hook is
    installed in the local git workspace
    (`$ANDROID_ROOT/system/memory/libmeminfo/.git/hooks/commit-msg`) so that
    `Change-Id` trailers are dynamically generated and appended to each commit
    message.

---

## Continuous Autonomous Loop Workflow

```mermaid
flowchart TD
    A[Start / Initialize Environment] --> B[Step 1: Save Baseline Coverage Statistics]
    B --> C[Step 2: Run Build & Test on Device with Coverage]
    C --> D[Step 3: Inspect sysmeminfo.cpp.html in LATEST results]
    D --> E{All lines covered or\nruled unreachable?}
    E -- Yes --> F[Step 9: Finalize Local Commits and Report Stats]
    E -- No --> G[Step 4: Pick missing coverage & implement unit test]
    G --> H[Step 5: Re-build & Test on Device with Coverage]
    H --> I{Coverage\nSuccessfully Added?}
    I -- Yes --> J[Step 7: Create Staged Commit with Bug 493751434 and TAG=agy]
    J --> D
    I -- No --> K{Is code impossible\nto reach?}
    K -- No --> L[Step 6a: Re-write / Re-do test code]
    L --> H
    K -- Yes --> M[Step 6b: Document in .agents/plans/code_coverage/unreachable.md]
    M --> J
```

---

### Step 1: Save Baseline Coverage Statistics

Before adding any new unit tests, compile and run the test suite on the target
device with experimental coverage to record baseline stats:
```bash
cd $ANDROID_ROOT
source build/envsetup.sh
lunch <LUNCH_TARGET>
atest-dev libmeminfo_test --experimental-coverage --code-under-test libmeminfo_test
```
Locate the baseline `sysmeminfo.cpp.html` report under the latest `atest` output folder:
```bash
find /tmp/atest_result_$USER/LATEST/ -name "sysmeminfo.cpp.html"
```
Record the initial coverage statistics (Function, Line, Region, and Branch coverage) to use for the final comparison.

The measured baseline coverage statistics for `sysmeminfo.cpp` are:
- **Function Coverage**: 79.31% (23/29)
- **Line Coverage**: 67.28% (327/486)
- **Region Coverage**: 34.09% (300/880)
- **Branch Coverage**: 33.51% (130/388)

### Step 2: Run Build & Test on Device with Coverage

During each iteration, re-compile and run the test suite to evaluate the latest coverage state:
```bash
atest-dev libmeminfo_test --experimental-coverage --code-under-test libmeminfo_test
```

### Step 3: Coverage Report Inspection

Inspect `sysmeminfo.cpp.html` in `/tmp/atest_result_$USER/LATEST/` to identify unreached lines, branch splits, or error logging blocks inside `sysmeminfo.cpp`.

### Step 4: Targeted Test Implementation

-   Select one discrete set of missing coverage inside [sysmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/sysmeminfo.cpp) to address.
-   Implement a new unit test targeting this block inside [tests/sysmeminfo_test.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/tests/sysmeminfo_test.cpp).
-   **Do not rewrite or modify any public API behavior.** All test code must remain purely validation-oriented.
-   Add a descriptive C++ comment directly above each test case describing the exact feature or error path being tested.

### Step 5: Verification and Delta Check

Re-build and run `atest-dev` as described in Step 2. Verify that the latest test successfully ran, passed, and captured the targeted lines inside `sysmeminfo.cpp.html`.

### Step 6: Handling Failures & Unreachable Code

-   **Iterative Refinement**: If the test fails to cover the target lines, refine the test case and re-execute Step 5.
-   **Unreachable Code**: If thorough analysis proves that a code path is impossible to reach hermetically (e.g. hardware failure returns from syscalls, PFN array corruption, kernel config inconsistencies), append a detailed technical justification to the bottom of [.agents/plans/code_coverage/unreachable.md](file://$ANDROID_ROOT/system/memory/libmeminfo/.agents/plans/code_coverage/unreachable.md) under a structured Markdown table:
    ```markdown
    | Line Range | Function / Block | Rationale / Architectural Reason |
    | :--- | :--- | :--- |
    | L120-L125 | `ReadSlabInfo()` | Explains why this kernel block cannot fail under normal OS states. |
    ```

### Step 7: Staged Commit Generation

Create a new atomic local commit for the added test (or unreachable documentation update). The commit must follow Android formatting guidelines, specify Bug `493751434`, and include the Gerrit `Change-Id:` trailer:

#### Commit Message Format:

```text
libmeminfo: Add unit test coverage for sysmeminfo <feature/error path>

Adds targeted unit tests in tests/sysmeminfo_test.cpp to exercise <specific path>
in sysmeminfo.cpp, confirmed via atest experimental coverage on device.

Bug: 493751434
Test: atest-dev libmeminfo_test
Flag: EXEMPT TEST_ONLY
TAG=agy
Change-Id: <automatically appended by commit-msg hook>
```

### Step 8: Loop Repeat

Repeat Steps 3 through 7 continuously until 100% code coverage for [sysmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/sysmeminfo.cpp) is achieved or all remaining blocks are documented inside [.agents/plans/code_coverage/unreachable.md](file://$ANDROID_ROOT/system/memory/libmeminfo/.agents/plans/code_coverage/unreachable.md).

### Step 9: Finalize Local Commits and Report Stats

Once all lines are resolved:
1. Run a final coverage execution to generate the final report.
2. Isolate the final coverage metrics for `sysmeminfo.cpp` and compare them against the baseline stats collected in Step 1.
3. Amend the final commit in your stack to append the before vs. after coverage comparison:

```text
libmeminfo: Add comprehensive unit tests for SysMemInfo member functions and error paths

Implement extensive unit tests to achieve high code coverage for sysmeminfo.cpp.
Specifically covers:
- <summary of features tested in the final stack>

Also introduces unreachable.md changes to provide rigorous technical justification for
the remaining uncovered lines, explaining why these kernel-level syscall errors
and asynchronous race conditions cannot be tested hermetically.

sysmeminfo.cpp Code Coverage Comparison:
- Function Coverage: <before>% (<before_ratio>) -> <after>% (<after_ratio>)
- Line Coverage: <before>% (<before_ratio>) -> <after>% (<after_ratio>)
- Region Coverage: <before>% (<before_ratio>) -> <after>% (<after_ratio>)
- Branch Coverage: <before>% (<before_ratio>) -> <after>% (<after_ratio>)

Bug: 493751434
Test: atest-dev libmeminfo_test --experimental-coverage --code-under-test libmeminfo_test
Flag: EXEMPT TEST_ONLY
TAG=agy
Change-Id: <automatically appended by commit-msg hook>
```

All commits must remain local in the git repository. Do NOT mail or push changes to Gerrit without human developer approval.
