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

#include <sys/types.h>
#include <unistd.h>

#include <gtest/gtest.h>

#include <string>

#include <meminfo/androidprocheaps.h>

#include <android-base/file.h>

using namespace android::meminfo;


TEST(AndroidProcHeaps, ExtractAndroidHeapStatsTest) {
    pid_t pid = getpid();
    AndroidHeapStats stats[_NUM_HEAP];
    memset(stats, 0, sizeof(stats));
    bool foundSwapPss;

    ASSERT_TRUE(ExtractAndroidHeapStats(pid, stats, &foundSwapPss));

    uint64_t total_pss = 0;
    for (int i = 0; i < _NUM_CORE_HEAP; i++) {
        total_pss += stats[i].pss;
    }

    ASSERT_GT(total_pss, 0);
}

TEST(AndroidProcHeaps, ExtractAndroidHeapStatsFromFileTest) {
    std::string smaps =
            R"smaps(12c00000-13440000 rw-p 00000000 00:00 0  [anon:dalvik-main space (region space)]
Name:           [anon:dalvik-main space (region space)]
Size:               8448 kB
KernelPageSize:        4 kB
MMUPageSize:           4 kB
Rss:                2652 kB
Pss:                2652 kB
Shared_Clean:        840 kB
Shared_Dirty:         40 kB
Private_Clean:        84 kB
Private_Dirty:      2652 kB
Referenced:         2652 kB
Anonymous:          2652 kB
AnonHugePages:         0 kB
ShmemPmdMapped:        0 kB
Shared_Hugetlb:        0 kB
Private_Hugetlb:       0 kB
Swap:                102 kB
SwapPss:              70 kB
Locked:             2652 kB
VmFlags: rd wr mr mw me ac
)smaps";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(smaps, tf.fd));

    bool foundSwapPss;
    AndroidHeapStats stats[_NUM_HEAP];
    ASSERT_TRUE(ExtractAndroidHeapStatsFromFile(tf.path, stats, &foundSwapPss));

    AndroidHeapStats actualStats;
    for (int i = 0; i < _NUM_CORE_HEAP; i++) {
        actualStats.pss += stats[i].pss;
        actualStats.swappablePss += stats[i].swappablePss;
        actualStats.rss += stats[i].rss;
        actualStats.privateDirty += stats[i].privateDirty;
        actualStats.sharedDirty += stats[i].sharedDirty;
        actualStats.privateClean += stats[i].privateClean;
        actualStats.sharedClean += stats[i].sharedClean;
        actualStats.swappedOut += stats[i].swappedOut;
        actualStats.swappedOutPss += stats[i].swappedOutPss;
    }
    EXPECT_EQ(actualStats.pss, 2652);
    EXPECT_EQ(actualStats.swappablePss, 0);
    EXPECT_EQ(actualStats.rss, 2652);
    EXPECT_EQ(actualStats.privateDirty, 2652);
    EXPECT_EQ(actualStats.sharedDirty, 40);
    EXPECT_EQ(actualStats.privateClean, 84);
    EXPECT_EQ(actualStats.sharedClean, 840);
    EXPECT_EQ(actualStats.swappedOut, 102);
    EXPECT_EQ(actualStats.swappedOutPss, 70);
}

TEST(AndroidProcessHeaps, TestExtractAndroidBitmapStats) {
    std::string smaps =
            "12c00000-12c64000 rw-s 00000000 00:01 123                "
            "/dev/ashmem/bitmap/allocate_0_100x100_size-40000_id-123 (deleted)\n"
            "Size:                400 kB\n"
            "Pss:                 400 kB\n"
            "12cc8000-12d2c000 rw-s 00000000 00:01 124                "
            "/dev/ashmem/bitmap/allocate_2_100x100_size-40000_id-456 (deleted)\n"
            "Size:                400 kB\n"
            "Pss:                 400 kB\n"
            "12d2c000-12d3c000 rw-s 00000000 00:01 125                /dev/ashmem/bitmap "
            "(deleted)\n"
            "Size:                 64 kB\n"
            "Pss:                  64 kB\n"
            "12d3c000-12d4c000 rw-s 00000000 00:01 126                /memfd:bitmap (deleted)\n"
            "Size:                 64 kB\n"
            "Pss:                  64 kB\n";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(android::base::WriteStringToFd(smaps, tf.fd));

    AndroidHeapStats stats[_NUM_HEAP];
    memset(&stats, 0, sizeof(stats));
    bool foundSwapPss;
    AndroidBitmapStats bitmap_stats;

    ASSERT_TRUE(ExtractAndroidHeapStatsFromFile(tf.path, stats, &foundSwapPss, &bitmap_stats));
    EXPECT_EQ(bitmap_stats.total_count, 4);
    EXPECT_EQ(bitmap_stats.total_size_kb, 928);
    EXPECT_EQ(bitmap_stats.unique_count, 4);
    EXPECT_EQ(bitmap_stats.unique_size_kb, 928);
}
