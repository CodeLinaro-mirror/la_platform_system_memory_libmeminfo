# Autonomous Code Coverage Plan for procmeminfo.cpp

This document outlines the continuous, autonomous loop plan designed to achieve
100% code coverage for [procmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/procmeminfo.cpp)
within the system/memory/libmeminfo/ directory, or rigorously categorize and
document any unreachable code as impossible to reach.

---

## Assumptions & Prerequisites

1. **Environment Initialization:** The Android build environment must be
   explicitly initialized in any non-interactive shell session prior to
   invoking build or test commands. Ask the user for absolute path for the
   root of Andorid source tree. Set `ANDROID_ROOT` environment variable to
   that path. All build and test commands must be executed from the
   Android source tree root at `$ANDROID_ROOT`:
   ```bash
   cd $ANDROID_ROOT
   source build/envsetup.sh
   lunch cf_x86_64_phone-trunk_staging-userdebug
   ```
2. **Build Target:** The Android tree is fully built for
   cf_x86_64_phone-trunk_staging-userdebug. All subsequent builds and test
   executions must maintain and use this exact target configuration.
3. **Device Execution:** Assume a cuttlefish virtual device (cf) is already
   actively running and that you have `adb root` access to that target. All
   tests will be executed on the device using `adb` without the `--host` flag.
4. **Agent Skills:** The `commit-guidance` skill must be available to the agent
   for Step 6.

---

## Continuous Autonomous Loop Workflow

```mermaid
flowchart TD
    A[Start / Initialize Environment] --> B[Step 1: Build & Test on Device with Coverage]
    B --> C[Step 2: Inspect procmeminfo.cpp.html in LATEST results]
    C --> D{All lines covered or<br/>ruled unreachable?}
    D -- Yes --> E[Step 8: Finalize Local Commits]
    D -- No --> F[Step 3: Pick missing coverage & implement unit test]
    F --> G[Step 4: Re-build & Test on Device with Coverage]
    G --> H{Coverage<br/>Successfully Added?}
    H -- Yes --> I[Step 6: Create Local Commit with Bug 493751434]
    I --> C
    H -- No --> J{Is code impossible<br/>to reach?}
    J -- No --> K[Step 5a: Re-write / Re-do test code]
    K --> G
    J -- Yes --> L[Step 5b: Document in unreachable.md]
    L --> I
```

---

### Step 1: Baseline Build and Coverage Measurement
- **Action:** Initialize the build environment and execute the test suite on
  the device with experimental coverage targeting the `libmeminfo` module.
- **Command:**
  ```bash
  cd $ANDROID_ROOT
  source build/envsetup.sh
  lunch cf_x86_64_phone-trunk_staging-userdebug
  atest-dev libmeminfo_test --experimental-coverage --code-under-test libmeminfo
  ```

### Step 2: Coverage Report Inspection
- **Action:** Locate and inspect the generated HTML coverage report for
  [procmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/procmeminfo.cpp).
- **Report Location:** `atest-dev` outputs results to timestamped directories
  under `/tmp/atest_result_$USER/`. Find the exact path of the generated HTML
  report using:
  ```bash
  find /tmp/atest_result_$USER/LATEST/ -name "procmeminfo.cpp.html"
  ```
- **Analysis:** Evaluate per-line coverage changes to identify exact lines,
  branches, or error-handling paths in
  [procmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/procmeminfo.cpp)
  that currently lack test coverage.

### Step 3: Targeted Test Implementation
- **Action:** Select one discrete set of missing code coverage from
  [procmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/procmeminfo.cpp)
  to address.
- **Implementation:** Write a new unit test or add new test code in
  [libmeminfo_test.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/libmeminfo_test.cpp)
  specifically tailored to exercise that unreached path.
- **Documentation Requirement:** Add a clear, descriptive comment directly above
  each new test added to explain exactly what behavior, edge case, or error
  condition that test is validating.

### Step 4: Verification and Delta Check
- **Action:** Re-build and test on the device at the current coverage level to
  verify the newly implemented test.
- **Command:**
  ```bash
  atest-dev libmeminfo_test --experimental-coverage --code-under-test libmeminfo
  ```
- **Inspection:** Check the updated HTML report located in
  `/tmp/atest_result_$USER/LATEST/` to confirm the expected code coverage was
  successfully added to
  [procmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/procmeminfo.cpp).

### Step 5: Handling Failures & Unreachable Code
- **Iterative Refinement:** If the test from Step 3 was not successful in adding
  coverage, try again by re-writing or re-doing the test code to properly reach
  the target lines.
- **Unreachable Code Documentation:** If thorough analysis proves that it is
  impossible to reach a specific section of code (e.g., defensive checks for
  impossible architectural states), document it in
  [unreachable.md](unreachable.md).
- **Format for [unreachable.md](unreachable.md):**
  Maintain a structured markdown table in the file with the following format:
  ```markdown
  # Unreachable Code Paths in procmeminfo.cpp

  | Line Range | Function / Block | Rationale / Architectural Reason |
  | :--- | :--- | :--- |
  | L120-L125 | `ReadVmaStats()` | Defensive check for null pointer that is guaranteed non-null by caller. |
  ```
- **Continuation:** Once documented in
  [unreachable.md](unreachable.md),
  proceed to Step 6 to commit the unreachable code documentation update.

### Step 6: Atomic Commit Generation
- **Condition:** Upon successfully adding and verifying new code coverage for a
  targeted section in Step 4, OR upon documenting unreachable code in
  [unreachable.md](unreachable.md)
  in Step 5.
- **Action:** Create a new, individual git commit locally in the git repository
  using the Android commit skill (commit-guidance) and verify code style
  compliance with alint.
- **Metadata & Footers:** Tag the commit message with Bug 493751434 and include
  a mandatory `Flag:` footer as required by Android commit guidelines.
- **Example Commit Message (Unit Test Coverage):**
  ```text
  libmeminfo: Add unit test coverage for <feature/error path>

  Adds targeted unit tests in libmeminfo_test.cpp to exercise <specific path>
  in procmeminfo.cpp, confirmed via atest experimental coverage on device.

  Bug: 493751434
  Test: atest-dev libmeminfo_test --experimental-coverage --code-under-test libmeminfo
  Flag: EXEMPT TEST_ONLY
  ```
- **Example Commit Message (Unreachable Code Documentation):**
  ```text
  libmeminfo: Document unreachable code path in procmeminfo.cpp

  Documents verified unreachable code path <specific path> and architectural
  rationale in unreachable.md following comprehensive coverage analysis.

  Bug: 493751434
  Test: None
  Flag: EXEMPT DOCS_ONLY
  ```

### Step 7: Loop Repeat
- **Action:** Repeat Steps 2 through 6 continuously until all lines of
  [procmeminfo.cpp](file://$ANDROID_ROOT/system/memory/libmeminfo/procmeminfo.cpp)
  have verified test coverage OR have been definitively ruled out and documented
  as impossible to reach in
  [unreachable.md](unreachable.md).

### Step 8: Finalize Local Commits
- **Commit Maintenance:** All generated commits (both test coverage additions
  and unreachable code documentation) are maintained strictly locally in the git
  repository. Do NOT upload or mail changes to Gerrit.
