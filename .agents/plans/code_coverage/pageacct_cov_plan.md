# Autonomous Code Coverage Plan for pageacct.cpp

This document outlines the continuous, autonomous loop plan designed to achieve
100% code coverage for `system/memory/libmeminfo/pageacct.cpp` or document any
unreachable blocks in `unreachable.md`.

---

## Continuous Autonomous Loop Workflow

For each iteration:
1. Run baseline or incremental coverage measurement.
2. Locate unreached lines in the coverage report.
3. Pick a discrete set of gaps and implement unit tests inside `tests/pageacct_test.cpp`.
4. Compile and run standalone tests on the configured ADB target device.
5. Generate atomic git commits tagged with Bug 493751434 and Gerrit Change-Id.

---

### Step 1: Save Baseline Coverage Statistics

Compile and run baseline coverage before adding new tests:
```bash
atest-dev libmeminfo_test --experimental-coverage
```

Baseline coverage statistics for `pageacct.cpp` (measured on Cuttlefish target):
- **Function Coverage**: 55.56% (5/9)
- **Line Coverage**: 46.81% (44/94)
- **Region Coverage**: 33.03% (73/221)
- **Branch Coverage**: 24.00% (24/100)

### Target Gaps & Test Checkpoints

- **Iteration 1**: `PageAcct::PageMapCount` and defensive `nullptr` checks.
- **Iteration 2**: Public bitwise flag helpers (`page_present`, `page_swapped`, `page_pfn`).
- **Iteration 3**: Idle page tracking bitmap APIs (`IsPageIdle`, `MarkPageIdle`, `GetPageIdle`).
