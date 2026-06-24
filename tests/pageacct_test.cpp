/*
 * Copyright (C) 2018 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <unistd.h>

#include <gtest/gtest.h>

#include <meminfo/pageacct.h>

#include "test_utils.h"

using namespace android::meminfo;

static bool is_page_size_emulated() {
#if defined(__x86_64__)
    return getpagesize() != 4096;
#else
    return false;
#endif
}

TEST(PageAcct, PageFlags) {
    SUPPRESS_EXPECTED_LOGS();
    uint64_t flags = 0;
    bool success = PageAcct::Instance().PageFlags(0, &flags);
    bool expected_success = (getuid() == 0) || is_page_size_emulated();
    if (expected_success) {
        ASSERT_TRUE(success);
    } else {
        // we should correctly fail if the test was executed as
        // a non-root uid on a non-emulated architecture.
        ASSERT_FALSE(success);
    }
}

// Verifies the PageAcct::PageMapCount functionality.
TEST(PageAcct, PageMapCount) {
    SUPPRESS_EXPECTED_LOGS();
    uint64_t mapcount = 0;
    bool success = PageAcct::Instance().PageMapCount(0, &mapcount);
    bool expected_success = (getuid() == 0) || is_page_size_emulated();
    if (expected_success) {
        ASSERT_TRUE(success);
    } else {
        ASSERT_FALSE(success);
    }
}

// Verifies that passing nullptr to PageFlags and PageMapCount returns false gracefully.
TEST(PageAcct, TestPageAcctNullptrHandling) {
    ASSERT_FALSE(PageAcct::Instance().PageFlags(0, nullptr));
    ASSERT_FALSE(PageAcct::Instance().PageMapCount(0, nullptr));
}

// Verifies public bitwise helpers page_present, page_swapped, and page_pfn.
TEST(PageAcct, TestPublicHelpers) {
    // Pagemap present bit is Bit 63.
    uint64_t present_val = 1ULL << 63;
    EXPECT_TRUE(page_present(present_val));
    EXPECT_FALSE(page_swapped(present_val));

    // Pagemap swapped bit is Bit 62.
    uint64_t swapped_val = 1ULL << 62;
    EXPECT_FALSE(page_present(swapped_val));
    EXPECT_TRUE(page_swapped(swapped_val));

    // PFN occupies bits 0-54.
    uint64_t pfn_val = 0x12345678ULL;
    uint64_t present_with_pfn = present_val | pfn_val;
    EXPECT_TRUE(page_present(present_with_pfn));
    EXPECT_EQ(page_pfn(present_with_pfn), pfn_val);
}

// Verifies PageAcct page idle tracking bitmap status and fallbacks.
TEST(PageAcct, TestPageIdleTracking) {
    SUPPRESS_EXPECTED_LOGS();
    int status = PageAcct::Instance().IsPageIdle(0);
    if (is_page_size_emulated()) {
        EXPECT_EQ(status, 0);
    } else if (PageAcct::KernelHasPageIdle()) {
        EXPECT_GE(status, 0);
    } else {
        EXPECT_EQ(status, -EOPNOTSUPP);
    }
}

// Verifies that PageFlags and PageMapCount fail gracefully with an invalid/out-of-bounds PFN.
TEST(PageAcct, TestPageAcctInvalidPfn) {
    SKIP_IF_NOT_ROOT();
    if (is_page_size_emulated()) {
        GTEST_SKIP() << "Page size emulation skips direct physical page reads";
    }

    uint64_t flags = 0;
    ASSERT_FALSE(PageAcct::Instance().PageFlags(0xffffffffffffffffULL, &flags));

    uint64_t mapcount = 0;
    ASSERT_FALSE(PageAcct::Instance().PageMapCount(0xffffffffffffffffULL, &mapcount));
}
