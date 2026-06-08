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

using namespace android::meminfo;

static bool is_page_size_emulated() {
#if defined(__x86_64__)
    return getpagesize() != 4096;
#else
    return false;
#endif
}

TEST(PageAcct, PageFlags) {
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
