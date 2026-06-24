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
13440000-13c80000 rw-p 00000000 00:00 0  [anon:dalvik-main space (region space)]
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
SwapPss:              30 kB
Locked:             2652 kB
VmFlags: rd wr mr mw me ac
)smaps";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(smaps, tf.fd));

    bool foundSwapPss = false;
    AndroidHeapStats stats[_NUM_HEAP] = {};
    ASSERT_TRUE(ExtractAndroidHeapStatsFromFile(tf.path, stats, &foundSwapPss));

    AndroidHeapStats actualStats = {};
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
    EXPECT_EQ(actualStats.pss, 5304);
    EXPECT_EQ(actualStats.swappablePss, 0);
    EXPECT_EQ(actualStats.rss, 5304);
    EXPECT_EQ(actualStats.privateDirty, 5304);
    EXPECT_EQ(actualStats.sharedDirty, 80);
    EXPECT_EQ(actualStats.privateClean, 168);
    EXPECT_EQ(actualStats.sharedClean, 1680);
    EXPECT_EQ(actualStats.swappedOut, 204);
    EXPECT_EQ(actualStats.swappedOutPss, 100);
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

// Verifies all name-based heap classification branches inside ExtractAndroidHeapStatsFromFile.
TEST(AndroidProcHeaps, ExtractAndroidHeapStatsComprehensiveClassificationsTest) {
    std::string smaps =
            "000000-001000 rw-p 0000 00:00 0 [heap]\n"
            "Size: 4\nPss: 4\n"
            "001000-002000 rw-p 0000 00:00 0 [anon:libc_malloc]\n"
            "Size: 4\nPss: 4\n"
            "002000-003000 rw-p 0000 00:00 0 [anon:scudo:internal]\n"
            "Size: 4\nPss: 4\n"
            "003000-004000 rw-p 0000 00:00 0 [anon:GWP-ASan]\n"
            "Size: 4\nPss: 4\n"
            "004000-005000 rw-p 0000 00:00 0 [stack]\n"
            "Size: 4\nPss: 4\n"
            "005000-006000 rw-p 0000 00:00 0 [anon:stack_and_tls:123]\n"
            "Size: 4\nPss: 4\n"
            "006000-007000 r-xp 0000 00:00 0 /lib/libnative.so\n"
            "Size: 4\nPss: 4\n"
            // Shared library BSS matching:
            "007000-008000 rw-p 0000 00:00 0\n"
            "Size: 4\nPss: 4\n"
            "008000-009000 r-xp 0000 00:00 0 /app.jar\n"
            "Size: 4\nPss: 4\n"
            "009000-00a000 r-xp 0000 00:00 0 /app.apk\n"
            "Size: 4\nPss: 4\n"
            "00a000-00b000 r-xp 0000 00:00 0 /font.ttf\n"
            "Size: 4\nPss: 4\n"
            "00b000-00c000 r-xp 0000 00:00 0 /app.odex\n"
            "Size: 4\nPss: 4\n"
            "00c000-00d000 r-xp 0000 00:00 0 /classes.dex\n"
            "Size: 4\nPss: 4\n"
            "00d000-00e000 r-xp 0000 00:00 0 system@framework@boot.vdex\n"
            "Size: 4\nPss: 4\n"
            "00e000-00f000 r-xp 0000 00:00 0 /app.vdex\n"
            "Size: 4\nPss: 4\n"
            "00f000-010000 r-xp 0000 00:00 0 /app.oat\n"
            "Size: 4\nPss: 4\n"
            "010000-011000 r-xp 0000 00:00 0 system/framework/boot.art\n"
            "Size: 4\nPss: 4\n"
            "011000-012000 r-xp 0000 00:00 0 /apex/boot.art]\n"
            "Size: 4\nPss: 4\n"
            "012000-013000 r-xp 0000 00:00 0 /app.art\n"
            "Size: 4\nPss: 4\n"
            "013000-014000 r-xp 0000 00:00 0 /dev/kgsl-3d0\n"
            "Size: 4\nPss: 4\n"
            "014000-015000 r-xp 0000 00:00 0 /dev/ashmem/CursorWindow\n"
            "Size: 4\nPss: 4\n"
            "015000-016000 r-xp 0000 00:00 0 /dev/ashmem/jit-zygote-cache\n"
            "Size: 4\nPss: 4\n"
            "016000-017000 r-xp 0000 00:00 0 /dev/ashmem/other\n"
            "Size: 4\nPss: 4\n"
            "017000-018000 r-xp 0000 00:00 0 /memfd:jit-cache\n"
            "Size: 4\nPss: 4\n"
            "018000-019000 r-xp 0000 00:00 0 /memfd:jit-zygote-cache\n"
            "Size: 4\nPss: 4\n"
            "019000-01a000 r-xp 0000 00:00 0 /memfd:CursorWindow\n"
            "Size: 4\nPss: 4\n"
            "01a000-01b000 r-xp 0000 00:00 0 /memfd:other\n"
            "Size: 4\nPss: 4\n"
            "01b000-01c000 rw-p 0000 00:00 0 [anon:dalvik-LinearAlloc]\n"
            "Size: 4\nPss: 4\n"
            "01c000-01d000 rw-p 0000 00:00 0 [anon:dalvik-alloc space]\n"
            "Size: 4\nPss: 4\n"
            "01d000-01e000 rw-p 0000 00:00 0 [anon:dalvik-main space]\n"
            "Size: 4\nPss: 4\n"
            "01e000-01f000 rw-p 0000 00:00 0 [anon:dalvik-large object space]\n"
            "Size: 4\nPss: 4\n"
            "01f000-020000 rw-p 0000 00:00 0 [anon:dalvik-free list large object space]\n"
            "Size: 4\nPss: 4\n"
            "020000-021000 rw-p 0000 00:00 0 [anon:dalvik-non moving space]\n"
            "Size: 4\nPss: 4\n"
            "021000-022000 rw-p 0000 00:00 0 [anon:dalvik-zygote space]\n"
            "Size: 4\nPss: 4\n"
            "022000-023000 rw-p 0000 00:00 0 [anon:dalvik-indirect ref]\n"
            "Size: 4\nPss: 4\n"
            "023000-024000 rw-p 0000 00:00 0 [anon:dalvik-jit-code-cache]\n"
            "Size: 4\nPss: 4\n"
            "024000-025000 rw-p 0000 00:00 0 [anon:dalvik-data-code-cache]\n"
            "Size: 4\nPss: 4\n"
            "025000-026000 rw-p 0000 00:00 0 [anon:dalvik-CompilerMetadata]\n"
            "Size: 4\nPss: 4\n"
            "026000-027000 rw-p 0000 00:00 0 [anon:dalvik-other]\n"
            "Size: 4\nPss: 4\n"
            "027000-028000 rw-p 0000 00:00 0 [anon:unclassified]\n"
            "Size: 4\nPss: 4\n"
            "028000-029000 rw-p 0000 00:00 0 /some/other/map.txt\n"
            "Size: 4\nPss: 4\n"
            "029000-02a000 r-xp 0000 00:00 0 /app_empty.apk\n"
            "Size: 4\nPss: 0\n"
            "02b000-02c000 r-xp 0000 00:00 0 /lib/libempty.so\n"
            "Size: 4\nPss: 0\n"
            "02c000-02d000 r-xp 0000 00:00 0 /app_empty.jar\n"
            "Size: 4\nPss: 0\n"
            "02d000-02e000 r-xp 0000 00:00 0 /app_empty.odex\n"
            "Size: 4\nPss: 0\n"
            "02e000-02f000 r-xp 0000 00:00 0 /classes_empty.dex\n"
            "Size: 4\nPss: 0\n"
            "02f000-030000 r-xp 0000 00:00 0 system@framework@boot_empty.vdex\n"
            "Size: 4\nPss: 0\n"
            "030000-031000 r-xp 0000 00:00 0 /app_empty.vdex\n"
            "Size: 4\nPss: 0\n"
            "031000-032000 r-xp 0000 00:00 0 /app_empty.oat\n"
            "Size: 4\nPss: 0\n"
            "032000-033000 r-xp 0000 00:00 0 system/framework/boot_empty.art\n"
            "Size: 4\nPss: 0\n"
            "033000-034000 r-xp 0000 00:00 0 /apex/boot_empty.art]\n"
            "Size: 4\nPss: 0\n"
            "034000-035000 r-xp 0000 00:00 0 /app_empty.art\n"
            "Size: 4\nPss: 0\n"
            "035000-036000 r-xp 0000 00:00 0 /font_empty.ttf\n"
            "Size: 4\nPss: 0\n"
            "036000-037000 rw-p 0000 00:00 0 /dev/binder\n"
            "Size: 4\nPss: 4\n";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(smaps, tf.fd));

    AndroidHeapStats stats[_NUM_HEAP] = {};
    bool foundSwapPss = false;

    ASSERT_TRUE(ExtractAndroidHeapStatsFromFile(tf.path, stats, &foundSwapPss));

    // Verify core heaps
    EXPECT_EQ(stats[HEAP_NATIVE].pss, 16);
    EXPECT_EQ(stats[HEAP_STACK].pss, 8);
    EXPECT_EQ(stats[HEAP_SO].pss, 8);
    EXPECT_EQ(stats[HEAP_JAR].pss, 4);
    EXPECT_EQ(stats[HEAP_APK].pss, 4);
    EXPECT_EQ(stats[HEAP_TTF].pss, 4);
    EXPECT_EQ(stats[HEAP_DEX].pss, 16);
    EXPECT_EQ(stats[HEAP_OAT].pss, 4);
    EXPECT_EQ(stats[HEAP_ART].pss, 12);
    EXPECT_EQ(stats[HEAP_GL_DEV].pss, 4);
    EXPECT_EQ(stats[HEAP_CURSOR].pss, 8);
    EXPECT_EQ(stats[HEAP_ASHMEM].pss, 4);
    EXPECT_EQ(stats[HEAP_DALVIK].pss, 24);
    EXPECT_EQ(stats[HEAP_DALVIK_OTHER].pss, 36);
    EXPECT_EQ(stats[HEAP_MEMFD].pss, 4);
    EXPECT_EQ(stats[HEAP_UNKNOWN].pss, 4);
    EXPECT_EQ(stats[HEAP_UNKNOWN_DEV].pss, 4);
    EXPECT_EQ(stats[HEAP_UNKNOWN_MAP].pss, 4);

    // Verify sub-heaps
    EXPECT_EQ(stats[HEAP_DEX_BOOT_VDEX].pss, 4);
    EXPECT_EQ(stats[HEAP_DEX_APP_DEX].pss, 8);
    EXPECT_EQ(stats[HEAP_DEX_APP_VDEX].pss, 4);
    EXPECT_EQ(stats[HEAP_ART_APP].pss, 4);
    EXPECT_EQ(stats[HEAP_ART_BOOT].pss, 8);
    EXPECT_EQ(stats[HEAP_DALVIK_NORMAL].pss, 8);
    EXPECT_EQ(stats[HEAP_DALVIK_LARGE].pss, 8);
    EXPECT_EQ(stats[HEAP_DALVIK_ZYGOTE].pss, 4);
    EXPECT_EQ(stats[HEAP_DALVIK_NON_MOVING].pss, 4);
    EXPECT_EQ(stats[HEAP_DALVIK_OTHER_LINEARALLOC].pss, 4);
    EXPECT_EQ(stats[HEAP_DALVIK_OTHER_ACCOUNTING].pss, 4);
    EXPECT_EQ(stats[HEAP_DALVIK_OTHER_ZYGOTE_CODE_CACHE].pss, 8);
    EXPECT_EQ(stats[HEAP_DALVIK_OTHER_APP_CODE_CACHE].pss, 12);
    EXPECT_EQ(stats[HEAP_DALVIK_OTHER_COMPILER_METADATA].pss, 4);
    EXPECT_EQ(stats[HEAP_DALVIK_OTHER_INDIRECT_REFERENCE_TABLE].pss, 4);
}

// Verifies that ExtractAndroidHeapStatsFromFile fails gracefully when given a nonexistent file.
TEST(AndroidProcHeaps, ExtractAndroidHeapStatsFromFileNonExistentFile) {
    AndroidHeapStats stats[_NUM_HEAP] = {};
    bool foundSwapPss = false;
    AndroidBitmapStats bitmap_stats = {};
    ASSERT_FALSE(ExtractAndroidHeapStatsFromFile("/nonexistent/file", stats, &foundSwapPss,
                                                 &bitmap_stats));
}
