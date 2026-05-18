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

#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include <meminfo/pageacct.h>
#include <meminfo/procmeminfo.h>
#include <meminfo/sysmeminfo.h>

#include <android-base/file.h>
#include <android-base/stringprintf.h>

using namespace android::meminfo;


static const pid_t pid = getpid();

TEST(ProcMemInfo, TestWorkingTestReset) {
    // Expect reset to succeed
    EXPECT_TRUE(ProcMemInfo::ResetWorkingSet(pid));
}

TEST(ProcMemInfo, UsageEmpty) {
    // If we created the object for getting working set,
    // the usage must be empty
    ProcMemInfo proc_mem(pid, true);
    const MemUsage& usage = proc_mem.Usage();
    EXPECT_EQ(usage.rss, 0);
    EXPECT_EQ(usage.vss, 0);
    EXPECT_EQ(usage.pss, 0);
    EXPECT_EQ(usage.uss, 0);
    EXPECT_EQ(usage.swap, 0);
}

TEST(ProcMemInfo, MapsNotEmpty) {
    // Make sure the process maps are never empty
    ProcMemInfo proc_mem(pid);
    const std::vector<Vma>& maps = proc_mem.Maps();
    EXPECT_FALSE(maps.empty());
}

TEST(ProcMemInfo, MapsUsageNotEmpty) {
    ProcMemInfo proc_mem(pid);
    const std::vector<Vma>& maps = proc_mem.Maps();
    EXPECT_FALSE(maps.empty());
    uint64_t total_pss = 0;
    uint64_t total_rss = 0;
    uint64_t total_uss = 0;
    for (auto& map : maps) {
        ASSERT_NE(0, map.usage.vss);
        total_rss += map.usage.rss;
        total_pss += map.usage.pss;
        total_uss += map.usage.uss;
    }

    // Crude check that stats are actually being read.
    EXPECT_NE(0, total_rss) << "RSS zero for all maps, that is not possible.";
    EXPECT_NE(0, total_pss) << "PSS zero for all maps, that is not possible.";
    EXPECT_NE(0, total_uss) << "USS zero for all maps, that is not possible.";
}

TEST(ProcMemInfo, MapsUsageEmpty) {
    ProcMemInfo proc_mem(pid);
    const std::vector<Vma>& maps = proc_mem.MapsWithoutUsageStats();
    EXPECT_FALSE(maps.empty());
    // Verify that all usage stats are zero in every map.
    for (auto& map : maps) {
        ASSERT_EQ(0, map.usage.vss);
        ASSERT_EQ(0, map.usage.rss);
        ASSERT_EQ(0, map.usage.pss);
        ASSERT_EQ(0, map.usage.uss);
        ASSERT_EQ(0, map.usage.swap);
        ASSERT_EQ(0, map.usage.swap_pss);
        ASSERT_EQ(0, map.usage.private_clean);
        ASSERT_EQ(0, map.usage.private_dirty);
        ASSERT_EQ(0, map.usage.shared_clean);
        ASSERT_EQ(0, map.usage.shared_dirty);
    }
}

TEST(ProcMemInfo, MapsUsageFillInLater) {
    ProcMemInfo proc_mem(pid);
    const std::vector<Vma>& maps = proc_mem.MapsWithoutUsageStats();
    EXPECT_FALSE(maps.empty());
    for (auto& map : maps) {
        Vma update_map(map);
        ASSERT_EQ(map.start, update_map.start);
        ASSERT_EQ(map.end, update_map.end);
        ASSERT_EQ(map.offset, update_map.offset);
        ASSERT_EQ(map.flags, update_map.flags);
        ASSERT_EQ(map.name, update_map.name);
        ASSERT_EQ(0, update_map.usage.vss);
        ASSERT_EQ(0, update_map.usage.rss);
        ASSERT_EQ(0, update_map.usage.pss);
        ASSERT_EQ(0, update_map.usage.uss);
        ASSERT_EQ(0, update_map.usage.swap);
        ASSERT_EQ(0, update_map.usage.swap_pss);
        ASSERT_EQ(0, update_map.usage.private_clean);
        ASSERT_EQ(0, update_map.usage.private_dirty);
        ASSERT_EQ(0, update_map.usage.shared_clean);
        ASSERT_EQ(0, update_map.usage.shared_dirty);
        ASSERT_TRUE(proc_mem.FillInVmaStats(update_map));
        // Check that at least one usage stat was updated.
        ASSERT_NE(0, update_map.usage.vss);
    }
}

TEST(ProcMemInfo, MapsUsageFillInAll) {
    ProcMemInfo proc_mem(pid);
    const std::vector<Vma>& maps = proc_mem.MapsWithoutUsageStats();
    EXPECT_FALSE(maps.empty());
    for (auto& map : maps) {
        ASSERT_EQ(0, map.usage.vss);
        ASSERT_EQ(0, map.usage.rss);
        ASSERT_EQ(0, map.usage.pss);
        ASSERT_EQ(0, map.usage.uss);
        ASSERT_EQ(0, map.usage.swap);
        ASSERT_EQ(0, map.usage.swap_pss);
        ASSERT_EQ(0, map.usage.private_clean);
        ASSERT_EQ(0, map.usage.private_dirty);
        ASSERT_EQ(0, map.usage.shared_clean);
        ASSERT_EQ(0, map.usage.shared_dirty);
    }
    // GetUsageStats' non-default parameter get_wss is false by default in
    // ProcMemInfo's constructor.
    ASSERT_TRUE(proc_mem.GetUsageStats(false));
    for (auto& map : maps) {
        // Check that at least one usage stat was updated.
        ASSERT_NE(0, map.usage.vss);
    }
}

TEST(ProcMemInfo, MapsWithPageIdle) {
    bool supported = PageAcct::KernelHasPageIdle();
    ProcMemInfo proc_mem(pid, true);
    const std::vector<Vma>& maps = proc_mem.MapsWithPageIdle();

    if (supported) {
        ASSERT_FALSE(maps.empty());
        uint64_t total_vss = 0;
        for (const auto& map : maps) {
            total_vss += map.usage.vss;
        }
        ASSERT_NE(0, total_vss);
    } else {
        ASSERT_TRUE(maps.empty());
    }
}

TEST(ProcMemInfo, PageMapPresent) {
    static constexpr size_t kNumPages = 20;
    size_t pagesize = getpagesize();
    void* ptr = mmap(nullptr, pagesize * (kNumPages + 2), PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    ASSERT_NE(MAP_FAILED, ptr);

    // Unmap the first page and the last page so that we guarantee this
    // map is in a map by itself.
    ASSERT_EQ(0, munmap(ptr, pagesize));
    uintptr_t addr = reinterpret_cast<uintptr_t>(ptr) + pagesize;
    ASSERT_EQ(0, munmap(reinterpret_cast<void*>(addr + kNumPages * pagesize), pagesize));

    ProcMemInfo proc_mem(getpid());
    const std::vector<Vma>& maps = proc_mem.MapsWithoutUsageStats();
    ASSERT_FALSE(maps.empty());

    // Find the vma associated with our previously created map.
    const Vma* test_vma = nullptr;
    for (const Vma& vma : maps) {
        if (vma.start == addr) {
            test_vma = &vma;
            break;
        }
    }
    ASSERT_TRUE(test_vma != nullptr) << "Cannot find test map.";

    // Verify that none of the pages are listed as present.
    std::vector<uint64_t> pagemap;
    ASSERT_TRUE(proc_mem.PageMap(*test_vma, &pagemap));
    ASSERT_EQ(kNumPages, pagemap.size());
    for (size_t i = 0; i < pagemap.size(); i++) {
        EXPECT_FALSE(android::meminfo::page_present(pagemap[i]))
                << "Page " << i << " is present and it should not be.";
    }

    // Make some of the pages present and verify that we see them
    // as present.
    uint8_t* data = reinterpret_cast<uint8_t*>(addr);
    data[0] = 1;
    data[pagesize * 5] = 1;
    data[pagesize * 11] = 1;

    ASSERT_TRUE(proc_mem.PageMap(*test_vma, &pagemap));
    ASSERT_EQ(kNumPages, pagemap.size());
    for (size_t i = 0; i < pagemap.size(); i++) {
        if (i == 0 || i == 5 || i == 11) {
            EXPECT_TRUE(android::meminfo::page_present(pagemap[i]))
                    << "Page " << i << " is not present and it should be.";
        } else {
            EXPECT_FALSE(android::meminfo::page_present(pagemap[i]))
                    << "Page " << i << " is present and it should not be.";
        }
    }

    ASSERT_EQ(0, munmap(reinterpret_cast<void*>(addr), kNumPages * pagesize));
}

TEST(ProcMemInfo, WssEmpty) {
    // If we created the object for getting usage,
    // the working set must be empty
    ProcMemInfo proc_mem(pid, false);
    const MemUsage& wss = proc_mem.Wss();
    EXPECT_EQ(wss.rss, 0);
    EXPECT_EQ(wss.vss, 0);
    EXPECT_EQ(wss.pss, 0);
    EXPECT_EQ(wss.uss, 0);
    EXPECT_EQ(wss.swap, 0);
}

TEST(ProcMemInfo, SwapOffsetsEmpty) {
    // If we created the object for getting working set,
    // the swap offsets must be empty
    ProcMemInfo proc_mem(pid, true);
    const std::vector<uint64_t>& swap_offsets = proc_mem.SwapOffsets();
    EXPECT_EQ(swap_offsets.size(), 0);
}

TEST(ProcMemInfo, IsSmapsSupportedTest) {
    // Check if /proc/self/smaps_rollup exists using the API.
    bool supported = IsSmapsRollupSupported();
    EXPECT_EQ(!access("/proc/self/smaps_rollup", F_OK | R_OK), supported);
}

TEST(ProcMemInfo, SmapsOrRollupTest) {
    // Make sure we can parse 'smaps_rollup' correctly
    std::string rollup =
            R"rollup(12c00000-7fe859e000 ---p 00000000 00:00 0                                [rollup]
Rss:              331908 kB
Pss:              202052 kB
Shared_Clean:     158492 kB
Shared_Dirty:      18928 kB
Private_Clean:     90472 kB
Private_Dirty:     64016 kB
Referenced:       318700 kB
Anonymous:         81984 kB
AnonHugePages:         0 kB
Shared_Hugetlb:        0 kB
Private_Hugetlb:       0 kB
Swap:               5344 kB
SwapPss:             442 kB
Locked:          1523537 kB)rollup";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(rollup, tf.fd));

    MemUsage stats;
    ASSERT_EQ(SmapsOrRollupFromFile(tf.path, &stats), true);
    EXPECT_EQ(stats.rss, 331908);
    EXPECT_EQ(stats.pss, 202052);
    EXPECT_EQ(stats.uss, 154488);
    EXPECT_EQ(stats.private_clean, 90472);
    EXPECT_EQ(stats.private_dirty, 64016);
    EXPECT_EQ(stats.swap_pss, 442);
}

TEST(ProcMemInfo, SmapsOrRollupSmapsTest) {
    // Make sure /proc/<pid>/smaps is parsed correctly
    std::string smaps =
            R"smaps(12c00000-13440000 rw-p 00000000 00:00 0                                  [anon:dalvik-main space (region space)]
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

    MemUsage stats;
    ASSERT_EQ(SmapsOrRollupFromFile(tf.path, &stats), true);
    EXPECT_EQ(stats.rss, 2652);
    EXPECT_EQ(stats.pss, 2652);
    EXPECT_EQ(stats.uss, 2736);
    EXPECT_EQ(stats.private_clean, 84);
    EXPECT_EQ(stats.private_dirty, 2652);
    EXPECT_EQ(stats.swap_pss, 70);
}

TEST(ProcMemInfo, SmapsOrRollupPssRollupTest) {
    // Make sure /proc/<pid>/smaps is parsed correctly
    // to get the PSS
    std::string smaps =
            R"smaps(12c00000-13440000 rw-p 00000000 00:00 0                                  [anon:dalvik-main space (region space)]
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

    uint64_t pss;
    ASSERT_EQ(SmapsOrRollupPssFromFile(tf.path, &pss), true);
    EXPECT_EQ(pss, 2652);
}

TEST(ProcMemInfo, SmapsOrRollupPssSmapsTest) {
    // Correctly parse smaps file to gather pss
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/smaps_short", exec_dir.c_str());

    uint64_t pss;
    ASSERT_EQ(SmapsOrRollupPssFromFile(path, &pss), true);
    EXPECT_EQ(pss, 19119);
}

TEST(ProcMemInfo, StatusVmRSSTest) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/status", exec_dir.c_str());

    uint64_t rss;
    ASSERT_EQ(StatusVmRSSFromFile(path, &rss), true);
    EXPECT_EQ(rss, 730764);
}

TEST(ProcMemInfo, StatusVmRSSBogusFileTest) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/smaps", exec_dir.c_str());

    uint64_t rss;
    ASSERT_EQ(StatusVmRSSFromFile(path, &rss), false);
}

TEST(ProcMemInfo, ForEachVmaFromMapsTest) {
    ProcMemInfo proc_mem(pid);
    std::vector<Vma> vmas;
    auto collect_vmas = [&](const Vma& v) {
        vmas.push_back(v);
        return true;
    };
    ASSERT_TRUE(proc_mem.ForEachVmaFromMaps(collect_vmas));
    ASSERT_GT(vmas.size(), 0);
}

TEST(ProcMemInfo, ForEachExistingVmaTest) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/smaps_short", exec_dir.c_str());
    ProcMemInfo proc_mem(pid);
    // Populate maps_.
    proc_mem.Smaps(path);
    std::vector<Vma> vmas;
    auto collect_vmas = [&](const Vma& v) {
        vmas.push_back(v);
        return true;
    };
    EXPECT_TRUE(proc_mem.ForEachExistingVma(collect_vmas));

    EXPECT_EQ(vmas.size(), 5);

    // Expect values to be equal to what we have in testdata1/smaps_short
    // Check for names
    EXPECT_EQ(vmas[0].name, "[anon:dalvik-zygote-jit-code-cache]");
    EXPECT_EQ(vmas[1].name, "/system/framework/x86_64/boot-framework.art");
    EXPECT_TRUE(vmas[2].name == "[anon:libc_malloc]" || vmas[2].name.starts_with("[anon:scudo:"))
            << "Unknown map name " << vmas[2].name;
    EXPECT_EQ(vmas[3].name, "/system/priv-app/SettingsProvider/oat/x86_64/SettingsProvider.odex");
    EXPECT_EQ(vmas[4].name, "/system/lib64/libhwui.so");

    // Check start address
    EXPECT_EQ(vmas[0].start, 0x54c00000);
    EXPECT_EQ(vmas[1].start, 0x701ea000);
    EXPECT_EQ(vmas[2].start, 0x70074dd8d000);
    EXPECT_EQ(vmas[3].start, 0x700755a2d000);
    EXPECT_EQ(vmas[4].start, 0x7007f85b0000);

    // Check end address
    EXPECT_EQ(vmas[0].end, 0x56c00000);
    EXPECT_EQ(vmas[1].end, 0x70cdb000);
    EXPECT_EQ(vmas[2].end, 0x70074ee0d000);
    EXPECT_EQ(vmas[3].end, 0x700755a6e000);
    EXPECT_EQ(vmas[4].end, 0x7007f8b9b000);

    // Check Flags
    EXPECT_EQ(vmas[0].flags, PROT_READ | PROT_EXEC);
    EXPECT_EQ(vmas[1].flags, PROT_READ | PROT_WRITE);
    EXPECT_EQ(vmas[2].flags, PROT_READ | PROT_WRITE);
    EXPECT_EQ(vmas[3].flags, PROT_READ | PROT_EXEC);
    EXPECT_EQ(vmas[4].flags, PROT_READ | PROT_EXEC);

    // Check Shared
    EXPECT_FALSE(vmas[0].is_shared);
    EXPECT_FALSE(vmas[1].is_shared);
    EXPECT_FALSE(vmas[2].is_shared);
    EXPECT_FALSE(vmas[3].is_shared);
    EXPECT_FALSE(vmas[4].is_shared);

    // Check Offset
    EXPECT_EQ(vmas[0].offset, 0x0);
    EXPECT_EQ(vmas[1].offset, 0x0);
    EXPECT_EQ(vmas[2].offset, 0x0);
    EXPECT_EQ(vmas[3].offset, 0x00016000);
    EXPECT_EQ(vmas[4].offset, 0x001ee000);

    // Check Inode
    EXPECT_EQ(vmas[0].inode, 0);
    EXPECT_EQ(vmas[1].inode, 3165);
    EXPECT_EQ(vmas[2].inode, 0);
    EXPECT_EQ(vmas[3].inode, 1947);
    EXPECT_EQ(vmas[4].inode, 1537);

    // Check smaps specific fields
    ASSERT_EQ(vmas[0].usage.vss, 32768);
    EXPECT_EQ(vmas[1].usage.vss, 11204);
    EXPECT_EQ(vmas[2].usage.vss, 16896);
    EXPECT_EQ(vmas[3].usage.vss, 260);
    EXPECT_EQ(vmas[4].usage.vss, 6060);

    EXPECT_EQ(vmas[0].usage.rss, 2048);
    EXPECT_EQ(vmas[1].usage.rss, 11188);
    EXPECT_EQ(vmas[2].usage.rss, 15272);
    EXPECT_EQ(vmas[3].usage.rss, 260);
    EXPECT_EQ(vmas[4].usage.rss, 4132);

    EXPECT_EQ(vmas[0].usage.pss, 113);
    EXPECT_EQ(vmas[1].usage.pss, 2200);
    EXPECT_EQ(vmas[2].usage.pss, 15272);
    EXPECT_EQ(vmas[3].usage.pss, 260);
    EXPECT_EQ(vmas[4].usage.pss, 1274);

    EXPECT_EQ(vmas[0].usage.uss, 0);
    EXPECT_EQ(vmas[1].usage.uss, 1660);
    EXPECT_EQ(vmas[2].usage.uss, 15272);
    EXPECT_EQ(vmas[3].usage.uss, 260);
    EXPECT_EQ(vmas[4].usage.uss, 0);

    EXPECT_EQ(vmas[0].usage.private_clean, 0);
    EXPECT_EQ(vmas[1].usage.private_clean, 0);
    EXPECT_EQ(vmas[2].usage.private_clean, 0);
    EXPECT_EQ(vmas[3].usage.private_clean, 260);
    EXPECT_EQ(vmas[4].usage.private_clean, 0);

    EXPECT_EQ(vmas[0].usage.private_dirty, 0);
    EXPECT_EQ(vmas[1].usage.private_dirty, 1660);
    EXPECT_EQ(vmas[2].usage.private_dirty, 15272);
    EXPECT_EQ(vmas[3].usage.private_dirty, 0);
    EXPECT_EQ(vmas[4].usage.private_dirty, 0);

    EXPECT_EQ(vmas[0].usage.shared_clean, 0);
    EXPECT_EQ(vmas[1].usage.shared_clean, 80);
    EXPECT_EQ(vmas[2].usage.shared_clean, 0);
    EXPECT_EQ(vmas[3].usage.shared_clean, 0);
    EXPECT_EQ(vmas[4].usage.shared_clean, 4132);

    EXPECT_EQ(vmas[0].usage.shared_dirty, 2048);
    EXPECT_EQ(vmas[1].usage.shared_dirty, 9448);
    EXPECT_EQ(vmas[2].usage.shared_dirty, 0);
    EXPECT_EQ(vmas[3].usage.shared_dirty, 0);
    EXPECT_EQ(vmas[4].usage.shared_dirty, 0);

    EXPECT_EQ(vmas[0].usage.swap, 0);
    EXPECT_EQ(vmas[1].usage.swap, 0);
    EXPECT_EQ(vmas[2].usage.swap, 0);
    EXPECT_EQ(vmas[3].usage.swap, 0);
    EXPECT_EQ(vmas[4].usage.swap, 0);

    EXPECT_EQ(vmas[0].usage.swap_pss, 0);
    EXPECT_EQ(vmas[1].usage.swap_pss, 0);
    EXPECT_EQ(vmas[2].usage.swap_pss, 0);
    EXPECT_EQ(vmas[3].usage.swap_pss, 0);
    EXPECT_EQ(vmas[4].usage.swap_pss, 0);

}

TEST(ProcMemInfo, ForEachVmaFromFile_SmapsTest) {
    // Parse smaps file correctly to make callbacks for each virtual memory area (vma)
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/smaps_short", exec_dir.c_str());
    ProcMemInfo proc_mem(pid);

    std::vector<Vma> vmas;
    auto collect_vmas = [&](const Vma& v) {
        vmas.push_back(v);
        return true;
    };
    ASSERT_TRUE(ForEachVmaFromFile(path, collect_vmas));

    // We should get a total of 6 vmas
    ASSERT_EQ(vmas.size(), 6);

    // Expect values to be equal to what we have in testdata1/smaps_short
    // Check for names
    EXPECT_EQ(vmas[0].name, "[anon:dalvik-zygote-jit-code-cache]");
    EXPECT_EQ(vmas[1].name, "/system/framework/x86_64/boot-framework.art");
    EXPECT_TRUE(vmas[2].name == "[anon:libc_malloc]" || vmas[2].name.starts_with("[anon:scudo:"))
            << "Unknown map name " << vmas[2].name;
    EXPECT_EQ(vmas[3].name, "/system/priv-app/SettingsProvider/oat/x86_64/SettingsProvider.odex");
    EXPECT_EQ(vmas[4].name, "/system/lib64/libhwui.so");
    EXPECT_EQ(vmas[5].name, "[vsyscall]");

    // Check start address
    EXPECT_EQ(vmas[0].start, 0x54c00000);
    EXPECT_EQ(vmas[1].start, 0x701ea000);
    EXPECT_EQ(vmas[2].start, 0x70074dd8d000);
    EXPECT_EQ(vmas[3].start, 0x700755a2d000);
    EXPECT_EQ(vmas[4].start, 0x7007f85b0000);
    EXPECT_EQ(vmas[5].start, 0xffffffffff600000);

    // Check end address
    EXPECT_EQ(vmas[0].end, 0x56c00000);
    EXPECT_EQ(vmas[1].end, 0x70cdb000);
    EXPECT_EQ(vmas[2].end, 0x70074ee0d000);
    EXPECT_EQ(vmas[3].end, 0x700755a6e000);
    EXPECT_EQ(vmas[4].end, 0x7007f8b9b000);
    EXPECT_EQ(vmas[5].end, 0xffffffffff601000);

    // Check Flags
    EXPECT_EQ(vmas[0].flags, PROT_READ | PROT_EXEC);
    EXPECT_EQ(vmas[1].flags, PROT_READ | PROT_WRITE);
    EXPECT_EQ(vmas[2].flags, PROT_READ | PROT_WRITE);
    EXPECT_EQ(vmas[3].flags, PROT_READ | PROT_EXEC);
    EXPECT_EQ(vmas[4].flags, PROT_READ | PROT_EXEC);
    EXPECT_EQ(vmas[5].flags, PROT_READ | PROT_EXEC);

    // Check Shared
    EXPECT_FALSE(vmas[0].is_shared);
    EXPECT_FALSE(vmas[1].is_shared);
    EXPECT_FALSE(vmas[2].is_shared);
    EXPECT_FALSE(vmas[3].is_shared);
    EXPECT_FALSE(vmas[4].is_shared);
    EXPECT_FALSE(vmas[5].is_shared);

    // Check Offset
    EXPECT_EQ(vmas[0].offset, 0x0);
    EXPECT_EQ(vmas[1].offset, 0x0);
    EXPECT_EQ(vmas[2].offset, 0x0);
    EXPECT_EQ(vmas[3].offset, 0x00016000);
    EXPECT_EQ(vmas[4].offset, 0x001ee000);
    EXPECT_EQ(vmas[5].offset, 0x0);

    // Check Inode
    EXPECT_EQ(vmas[0].inode, 0);
    EXPECT_EQ(vmas[1].inode, 3165);
    EXPECT_EQ(vmas[2].inode, 0);
    EXPECT_EQ(vmas[3].inode, 1947);
    EXPECT_EQ(vmas[4].inode, 1537);
    EXPECT_EQ(vmas[5].inode, 0);

    // Check smaps specific fields
    ASSERT_EQ(vmas[0].usage.vss, 32768);
    EXPECT_EQ(vmas[1].usage.vss, 11204);
    EXPECT_EQ(vmas[2].usage.vss, 16896);
    EXPECT_EQ(vmas[3].usage.vss, 260);
    EXPECT_EQ(vmas[4].usage.vss, 6060);
    EXPECT_EQ(vmas[5].usage.vss, 4);

    EXPECT_EQ(vmas[0].usage.rss, 2048);
    EXPECT_EQ(vmas[1].usage.rss, 11188);
    EXPECT_EQ(vmas[2].usage.rss, 15272);
    EXPECT_EQ(vmas[3].usage.rss, 260);
    EXPECT_EQ(vmas[4].usage.rss, 4132);
    EXPECT_EQ(vmas[5].usage.rss, 0);

    EXPECT_EQ(vmas[0].usage.pss, 113);
    EXPECT_EQ(vmas[1].usage.pss, 2200);
    EXPECT_EQ(vmas[2].usage.pss, 15272);
    EXPECT_EQ(vmas[3].usage.pss, 260);
    EXPECT_EQ(vmas[4].usage.pss, 1274);
    EXPECT_EQ(vmas[5].usage.pss, 0);

    EXPECT_EQ(vmas[0].usage.uss, 0);
    EXPECT_EQ(vmas[1].usage.uss, 1660);
    EXPECT_EQ(vmas[2].usage.uss, 15272);
    EXPECT_EQ(vmas[3].usage.uss, 260);
    EXPECT_EQ(vmas[4].usage.uss, 0);
    EXPECT_EQ(vmas[5].usage.uss, 0);

    EXPECT_EQ(vmas[0].usage.private_clean, 0);
    EXPECT_EQ(vmas[1].usage.private_clean, 0);
    EXPECT_EQ(vmas[2].usage.private_clean, 0);
    EXPECT_EQ(vmas[3].usage.private_clean, 260);
    EXPECT_EQ(vmas[4].usage.private_clean, 0);
    EXPECT_EQ(vmas[5].usage.private_clean, 0);

    EXPECT_EQ(vmas[0].usage.private_dirty, 0);
    EXPECT_EQ(vmas[1].usage.private_dirty, 1660);
    EXPECT_EQ(vmas[2].usage.private_dirty, 15272);
    EXPECT_EQ(vmas[3].usage.private_dirty, 0);
    EXPECT_EQ(vmas[4].usage.private_dirty, 0);
    EXPECT_EQ(vmas[5].usage.private_dirty, 0);

    EXPECT_EQ(vmas[0].usage.shared_clean, 0);
    EXPECT_EQ(vmas[1].usage.shared_clean, 80);
    EXPECT_EQ(vmas[2].usage.shared_clean, 0);
    EXPECT_EQ(vmas[3].usage.shared_clean, 0);
    EXPECT_EQ(vmas[4].usage.shared_clean, 4132);
    EXPECT_EQ(vmas[5].usage.shared_clean, 0);

    EXPECT_EQ(vmas[0].usage.shared_dirty, 2048);
    EXPECT_EQ(vmas[1].usage.shared_dirty, 9448);
    EXPECT_EQ(vmas[2].usage.shared_dirty, 0);
    EXPECT_EQ(vmas[3].usage.shared_dirty, 0);
    EXPECT_EQ(vmas[4].usage.shared_dirty, 0);
    EXPECT_EQ(vmas[5].usage.shared_dirty, 0);

    EXPECT_EQ(vmas[0].usage.swap, 0);
    EXPECT_EQ(vmas[1].usage.swap, 0);
    EXPECT_EQ(vmas[2].usage.swap, 0);
    EXPECT_EQ(vmas[3].usage.swap, 0);
    EXPECT_EQ(vmas[4].usage.swap, 0);
    EXPECT_EQ(vmas[5].usage.swap, 0);

    EXPECT_EQ(vmas[0].usage.swap_pss, 0);
    EXPECT_EQ(vmas[1].usage.swap_pss, 0);
    EXPECT_EQ(vmas[2].usage.swap_pss, 0);
    EXPECT_EQ(vmas[3].usage.swap_pss, 0);
    EXPECT_EQ(vmas[4].usage.swap_pss, 0);
    EXPECT_EQ(vmas[5].usage.swap_pss, 0);
}

TEST(ProcMemInfo, ForEachVmaFromFile_MapsTest) {
    // Parse maps file correctly to make callbacks for each virtual memory area (vma)
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/maps_short", exec_dir.c_str());
    ProcMemInfo proc_mem(pid);

    std::vector<Vma> vmas;
    auto collect_vmas = [&](const Vma& v) {
        vmas.push_back(v);
        return true;
    };
    ASSERT_TRUE(ForEachVmaFromFile(path, collect_vmas, false));

    // We should get a total of 6 vmas
    ASSERT_EQ(vmas.size(), 6);

    // Expect values to be equal to what we have in testdata1/maps_short
    // Check for names
    EXPECT_EQ(vmas[0].name, "[anon:dalvik-zygote-jit-code-cache]");
    EXPECT_EQ(vmas[1].name, "/system/framework/x86_64/boot-framework.art");
    EXPECT_TRUE(vmas[2].name == "[anon:libc_malloc]" || vmas[2].name.starts_with("[anon:scudo:"))
            << "Unknown map name " << vmas[2].name;
    EXPECT_EQ(vmas[3].name, "/system/priv-app/SettingsProvider/oat/x86_64/SettingsProvider.odex");
    EXPECT_EQ(vmas[4].name, "/system/lib64/libhwui.so");
    EXPECT_EQ(vmas[5].name, "[vsyscall]");

    // Check start address
    EXPECT_EQ(vmas[0].start, 0x54c00000);
    EXPECT_EQ(vmas[1].start, 0x701ea000);
    EXPECT_EQ(vmas[2].start, 0x70074dd8d000);
    EXPECT_EQ(vmas[3].start, 0x700755a2d000);
    EXPECT_EQ(vmas[4].start, 0x7007f85b0000);
    EXPECT_EQ(vmas[5].start, 0xffffffffff600000);

    // Check end address
    EXPECT_EQ(vmas[0].end, 0x56c00000);
    EXPECT_EQ(vmas[1].end, 0x70cdb000);
    EXPECT_EQ(vmas[2].end, 0x70074ee0d000);
    EXPECT_EQ(vmas[3].end, 0x700755a6e000);
    EXPECT_EQ(vmas[4].end, 0x7007f8b9b000);
    EXPECT_EQ(vmas[5].end, 0xffffffffff601000);

    // Check Flags
    EXPECT_EQ(vmas[0].flags, PROT_READ | PROT_EXEC);
    EXPECT_EQ(vmas[1].flags, PROT_READ | PROT_WRITE);
    EXPECT_EQ(vmas[2].flags, PROT_READ | PROT_WRITE);
    EXPECT_EQ(vmas[3].flags, PROT_READ | PROT_EXEC);
    EXPECT_EQ(vmas[4].flags, PROT_READ | PROT_EXEC);
    EXPECT_EQ(vmas[5].flags, PROT_READ | PROT_EXEC);

    // Check Shared
    EXPECT_FALSE(vmas[0].is_shared);
    EXPECT_FALSE(vmas[1].is_shared);
    EXPECT_FALSE(vmas[2].is_shared);
    EXPECT_FALSE(vmas[3].is_shared);
    EXPECT_FALSE(vmas[4].is_shared);
    EXPECT_FALSE(vmas[5].is_shared);

    // Check Offset
    EXPECT_EQ(vmas[0].offset, 0x0);
    EXPECT_EQ(vmas[1].offset, 0x0);
    EXPECT_EQ(vmas[2].offset, 0x0);
    EXPECT_EQ(vmas[3].offset, 0x00016000);
    EXPECT_EQ(vmas[4].offset, 0x001ee000);
    EXPECT_EQ(vmas[5].offset, 0x0);

    // Check Inode
    EXPECT_EQ(vmas[0].inode, 0);
    EXPECT_EQ(vmas[1].inode, 3165);
    EXPECT_EQ(vmas[2].inode, 0);
    EXPECT_EQ(vmas[3].inode, 1947);
    EXPECT_EQ(vmas[4].inode, 1537);
    EXPECT_EQ(vmas[5].inode, 0);
}

TEST(ProcMemInfo, SmapsReturnTest) {
    // Make sure Smaps() is never empty for any process
    ProcMemInfo proc_mem(pid);
    auto vmas = proc_mem.Smaps();
    EXPECT_FALSE(vmas.empty());
}

TEST(ProcMemInfo, SmapsTest) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/smaps_short", exec_dir.c_str());
    ProcMemInfo proc_mem(pid);
    auto vmas = proc_mem.Smaps(path);

    ASSERT_FALSE(vmas.empty());
    // We should get a total of 5 vmas ([vsyscall] is excluded)
    ASSERT_EQ(vmas.size(), 5);

    // Expect values to be equal to what we have in testdata1/smaps_short
    // Check for sizes first
    ASSERT_EQ(vmas[0].usage.vss, 32768);
    EXPECT_EQ(vmas[1].usage.vss, 11204);
    EXPECT_EQ(vmas[2].usage.vss, 16896);
    EXPECT_EQ(vmas[3].usage.vss, 260);
    EXPECT_EQ(vmas[4].usage.vss, 6060);

    // Check for names
    EXPECT_EQ(vmas[0].name, "[anon:dalvik-zygote-jit-code-cache]");
    EXPECT_EQ(vmas[1].name, "/system/framework/x86_64/boot-framework.art");
    EXPECT_TRUE(vmas[2].name == "[anon:libc_malloc]" || vmas[2].name.starts_with("[anon:scudo:"))
            << "Unknown map name " << vmas[2].name;
    EXPECT_EQ(vmas[3].name, "/system/priv-app/SettingsProvider/oat/x86_64/SettingsProvider.odex");
    EXPECT_EQ(vmas[4].name, "/system/lib64/libhwui.so");

    EXPECT_EQ(vmas[0].usage.rss, 2048);
    EXPECT_EQ(vmas[1].usage.rss, 11188);
    EXPECT_EQ(vmas[2].usage.rss, 15272);
    EXPECT_EQ(vmas[3].usage.rss, 260);
    EXPECT_EQ(vmas[4].usage.rss, 4132);

    EXPECT_EQ(vmas[0].usage.pss, 113);
    EXPECT_EQ(vmas[1].usage.pss, 2200);
    EXPECT_EQ(vmas[2].usage.pss, 15272);
    EXPECT_EQ(vmas[3].usage.pss, 260);
    EXPECT_EQ(vmas[4].usage.pss, 1274);

    EXPECT_EQ(vmas[0].usage.uss, 0);
    EXPECT_EQ(vmas[1].usage.uss, 1660);
    EXPECT_EQ(vmas[2].usage.uss, 15272);
    EXPECT_EQ(vmas[3].usage.uss, 260);
    EXPECT_EQ(vmas[4].usage.uss, 0);

    EXPECT_EQ(vmas[0].usage.private_clean, 0);
    EXPECT_EQ(vmas[1].usage.private_clean, 0);
    EXPECT_EQ(vmas[2].usage.private_clean, 0);
    EXPECT_EQ(vmas[3].usage.private_clean, 260);
    EXPECT_EQ(vmas[4].usage.private_clean, 0);

    EXPECT_EQ(vmas[0].usage.private_dirty, 0);
    EXPECT_EQ(vmas[1].usage.private_dirty, 1660);
    EXPECT_EQ(vmas[2].usage.private_dirty, 15272);
    EXPECT_EQ(vmas[3].usage.private_dirty, 0);
    EXPECT_EQ(vmas[4].usage.private_dirty, 0);

    EXPECT_EQ(vmas[0].usage.shared_clean, 0);
    EXPECT_EQ(vmas[1].usage.shared_clean, 80);
    EXPECT_EQ(vmas[2].usage.shared_clean, 0);
    EXPECT_EQ(vmas[3].usage.shared_clean, 0);
    EXPECT_EQ(vmas[4].usage.shared_clean, 4132);

    EXPECT_EQ(vmas[0].usage.shared_dirty, 2048);
    EXPECT_EQ(vmas[1].usage.shared_dirty, 9448);
    EXPECT_EQ(vmas[2].usage.shared_dirty, 0);
    EXPECT_EQ(vmas[3].usage.shared_dirty, 0);
    EXPECT_EQ(vmas[4].usage.shared_dirty, 0);

    EXPECT_EQ(vmas[0].usage.swap, 0);
    EXPECT_EQ(vmas[1].usage.swap, 0);
    EXPECT_EQ(vmas[2].usage.swap, 0);
    EXPECT_EQ(vmas[3].usage.swap, 0);
    EXPECT_EQ(vmas[4].usage.swap, 0);

    EXPECT_EQ(vmas[0].usage.swap_pss, 0);
    EXPECT_EQ(vmas[1].usage.swap_pss, 0);
    EXPECT_EQ(vmas[2].usage.swap_pss, 0);
    EXPECT_EQ(vmas[3].usage.swap_pss, 0);
    EXPECT_EQ(vmas[4].usage.swap_pss, 0);
}

TEST(ProcMemInfo, SmapsPopulatesUsageTest) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/smaps_short", exec_dir.c_str());
    ProcMemInfo proc_mem(pid);
    auto vmas = proc_mem.Smaps(path, true);

    // Expect values to be equal to sums of usage in testdata1/smaps_short.
    EXPECT_EQ(proc_mem.Usage().vss, 67188);
    EXPECT_EQ(proc_mem.Usage().rss, 32900);
    EXPECT_EQ(proc_mem.Usage().pss, 19119);
    EXPECT_EQ(proc_mem.Usage().uss, 17192);
    EXPECT_EQ(proc_mem.Usage().private_clean, 260);
    EXPECT_EQ(proc_mem.Usage().private_dirty, 16932);
    EXPECT_EQ(proc_mem.Usage().shared_clean, 4212);
    EXPECT_EQ(proc_mem.Usage().shared_dirty, 11496);
    EXPECT_EQ(proc_mem.Usage().swap, 0);
    EXPECT_EQ(proc_mem.Usage().swap_pss, 0);
}

TEST(ProcMemInfo, ParseSizeToBytes_Valid) {
    EXPECT_EQ(std::optional<uint64_t>(0), ParseSizeToBytes("0MB"));
    EXPECT_EQ(std::optional<uint64_t>(1024), ParseSizeToBytes("1024B"));
    EXPECT_EQ(std::optional<uint64_t>(0), ParseSizeToBytes("0GiB"));
    EXPECT_EQ(std::optional<uint64_t>(1000), ParseSizeToBytes("1K"));
    EXPECT_EQ(std::optional<uint64_t>(1000), ParseSizeToBytes("1KB"));
    EXPECT_EQ(std::optional<uint64_t>(1024), ParseSizeToBytes("1KiB"));
    EXPECT_EQ(std::optional<uint64_t>(10 * 1000), ParseSizeToBytes("10KB"));
    EXPECT_EQ(std::optional<uint64_t>(10 * 1024), ParseSizeToBytes("10KiB"));
    EXPECT_EQ(std::optional<uint64_t>(100 * 1000), ParseSizeToBytes("100KB"));
    EXPECT_EQ(std::optional<uint64_t>(100 * 1024), ParseSizeToBytes("100KiB"));
    EXPECT_EQ(std::optional<uint64_t>(1000 * 1000), ParseSizeToBytes("1000KB"));
    EXPECT_EQ(std::optional<uint64_t>(1000 * 1024), ParseSizeToBytes("1000KiB"));
    EXPECT_EQ(std::optional<uint64_t>(70 * 1000 * 1000), ParseSizeToBytes("70M"));
    EXPECT_EQ(std::optional<uint64_t>(70 * 1000 * 1000), ParseSizeToBytes("70MB"));
    EXPECT_EQ(std::optional<uint64_t>(70 * 1024 * 1024), ParseSizeToBytes("70MiB"));
    EXPECT_EQ(std::optional<uint64_t>(700000 * 1000), ParseSizeToBytes("700000KB"));
    EXPECT_EQ(std::optional<uint64_t>(700000 * 1024), ParseSizeToBytes("700000KiB"));
    EXPECT_EQ(std::optional<uint64_t>(200 * 1000 * 1000), ParseSizeToBytes("200MB"));
    EXPECT_EQ(std::optional<uint64_t>(200 * 1024 * 1024), ParseSizeToBytes("200MiB"));
    EXPECT_EQ(std::optional<uint64_t>(1000 * 1000 * 1000), ParseSizeToBytes("1000MB"));
    EXPECT_EQ(std::optional<uint64_t>(1000 * 1024 * 1024), ParseSizeToBytes("1000MiB"));
    EXPECT_EQ(std::optional<uint64_t>(600ULL * 1024 * 1024 * 1024), ParseSizeToBytes("600GiB"));
    EXPECT_EQ(std::optional<uint64_t>(999ULL * 1000 * 1000 * 1000), ParseSizeToBytes("999GB"));
    EXPECT_EQ(std::optional<uint64_t>(999ULL * 1000 * 1000 * 1000), ParseSizeToBytes("999 gB"));
    EXPECT_EQ(std::optional<uint64_t>(999ULL * 1000 * 1000 * 1000), ParseSizeToBytes("999 gb"));
    EXPECT_EQ(std::optional<uint64_t>(9999ULL * 1000 * 1000 * 1000), ParseSizeToBytes("9999GB"));
    EXPECT_EQ(std::optional<uint64_t>(9000ULL * 1000 * 1000 * 1000),
              ParseSizeToBytes(" 9000 GB   "));
    EXPECT_EQ(std::optional<uint64_t>(1234ULL * 1000 * 1000 * 1000),
              ParseSizeToBytes(" 1234 GB  "));
    EXPECT_EQ(std::optional<uint64_t>(1234567890ULL * 1000), ParseSizeToBytes(" 1234567890 KB  "));
    EXPECT_EQ(std::optional<uint64_t>(1234567890ULL * 1024), ParseSizeToBytes(" 1234567890 KiB  "));
    EXPECT_EQ(std::optional<uint64_t>(123), ParseSizeToBytes("123B"));
}

TEST(ProcMemInfo, ParseSizeToBytes_Invalid) {
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("null"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes(""));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("     "));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("KB"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("123 dd"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("Invalid"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes(" ABC890 KB  "));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("-=+90 KB  "));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("--123"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("-KB"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("++123"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("+"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("+ 1 +"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("+--+ 1 +"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("1GB+"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes(" -1 b "));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes(" -0 gib "));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("+200MB"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("200"));
    EXPECT_EQ(std::nullopt, ParseSizeToBytes("0200MB"));
}



// Verifies ProcMemInfo::SmapsOrRollup member function on a live process.
TEST(ProcMemInfo, SmapsOrRollupMemberTest) {
    ProcMemInfo proc_mem(pid);
    MemUsage stats;
    ASSERT_TRUE(proc_mem.SmapsOrRollup(&stats));
    EXPECT_GT(stats.pss, 0);
}

// Verifies ProcMemInfo::SmapsOrRollupPss member function on a live process.
TEST(ProcMemInfo, SmapsOrRollupPssMemberTest) {
    ProcMemInfo proc_mem(pid);
    uint64_t pss;
    ASSERT_TRUE(proc_mem.SmapsOrRollupPss(&pss));
    EXPECT_GT(pss, 0);
}

// Verifies ProcMemInfo::StatusVmRSS member function on a live process.
TEST(ProcMemInfo, StatusVmRSSMemberTest) {
    ProcMemInfo proc_mem(pid);
    uint64_t rss;
    ASSERT_TRUE(proc_mem.StatusVmRSS(&rss));
    EXPECT_GT(rss, 0);
}

// Verifies ProcMemInfo::ForEachVmaFromMaps overload with buffer reuse.
TEST(ProcMemInfo, ForEachVmaFromMapsBufferTest) {
    ProcMemInfo proc_mem(pid);
    std::string buffer;
    int count = 0;
    ASSERT_TRUE(proc_mem.ForEachVmaFromMaps(
            [&](Vma&) {
                count++;
                return true;
            },
            buffer));
    EXPECT_GT(count, 0);
    EXPECT_FALSE(buffer.empty());
}

// Verifies ProcMemInfo::Smaps with swap offset collection enabled.
TEST(ProcMemInfo, SmapsSwapOffsetCollectionTest) {
    if (getuid() != 0) {
        GTEST_SKIP() << "Requires root access to read page map";
    }
    ProcMemInfo proc_mem(pid);
    auto vmas = proc_mem.Smaps("", true, true);
    EXPECT_GT(vmas.size(), 0);
}

// Verifies Smaps early return when maps_ is already populated.
TEST(ProcMemInfo, SmapsEarlyReturnTest) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/smaps_short", exec_dir.c_str());
    ProcMemInfo proc_mem(pid);
    auto vmas1 = proc_mem.Smaps(path);
    auto vmas2 = proc_mem.Smaps(path);
    EXPECT_EQ(vmas1.size(), vmas2.size());
}

// Verifies ForEachExistingVma error paths.
TEST(ProcMemInfo, ForEachExistingVmaErrorTest) {
    ProcMemInfo proc_mem(pid);
    EXPECT_FALSE(proc_mem.ForEachExistingVma([](Vma&) { return true; }));

    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string path = ::android::base::StringPrintf("%s/testdata1/smaps_short", exec_dir.c_str());
    // Ensure that maps_ is not empty before testing ForEachExistingVma() early abort,
    // as ForEachExistingVma() fails immediately if maps_ is empty.
    const auto& vmas = proc_mem.Smaps(path);
    ASSERT_FALSE(vmas.empty());

    EXPECT_FALSE(proc_mem.ForEachExistingVma([](Vma&) { return false; }));
}

// Verifies standalone *FromFile functions with invalid paths.
TEST(ProcMemInfo, FromFileInvalidPathTest) {
    MemUsage stats;
    EXPECT_FALSE(SmapsOrRollupFromFile("/nonexistent/path", &stats));

    uint64_t pss;
    EXPECT_FALSE(SmapsOrRollupPssFromFile("/nonexistent/path", &pss));

    uint64_t rss;
    EXPECT_FALSE(StatusVmRSSFromFile("/nonexistent/path", &rss));
}

// Verifies error handling when calling methods on an invalid PID.
TEST(ProcMemInfo, InvalidPidErrorTest) {
    ProcMemInfo proc_mem(-1);
    EXPECT_TRUE(proc_mem.Maps().empty());
    EXPECT_TRUE(proc_mem.MapsWithoutUsageStats().empty());
    EXPECT_EQ(proc_mem.Usage().pss, 0);
    EXPECT_TRUE(proc_mem.SwapOffsets().empty());

    std::vector<uint64_t> pagemap;
    Vma fake_vma = {0x1000, 0x2000, 0, 0, "", 0, false};
    EXPECT_FALSE(proc_mem.PageMap(fake_vma, &pagemap));

    EXPECT_TRUE(proc_mem.Smaps("", false, true).empty());
    EXPECT_FALSE(proc_mem.FillInVmaStats(fake_vma));

    EXPECT_FALSE(ProcMemInfo::ResetWorkingSet(-1));

    ProcMemInfo proc_mem_wss(-1, true);
    EXPECT_EQ(proc_mem_wss.Wss().pss, 0);
}

TEST(ProcMemInfo, ForEachVmaFromFileErrorTest) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string smaps_path =
            ::android::base::StringPrintf("%s/testdata1/smaps_short", exec_dir.c_str());
    std::string maps_path =
            ::android::base::StringPrintf("%s/testdata1/maps_short", exec_dir.c_str());

    // Verify that the files open and parse successfully with a callback that returns true,
    // ensuring that the subsequent EXPECT_FALSE failures are strictly caused by the callback
    // returning false.
    ASSERT_TRUE(ForEachVmaFromFile(smaps_path, [](Vma&) { return true; }, true));
    ASSERT_TRUE(ForEachVmaFromFile(maps_path, [](Vma&) { return true; }, false));
    EXPECT_FALSE(ForEachVmaFromFile(smaps_path, [](Vma&) { return false; }, true));
    EXPECT_FALSE(ForEachVmaFromFile(maps_path, [](Vma&) { return false; }, false));

    int count = 0;
    EXPECT_FALSE(ForEachVmaFromFile(
            smaps_path,
            [&count](Vma&) {
                count++;
                return count < 6;
            },
            true));

    TemporaryFile tf;
    ASSERT_TRUE(::android::base::WriteStringToFile("invalid maps line\n", tf.path));
    EXPECT_FALSE(ForEachVmaFromFile(tf.path, [](Vma&) { return true; }, false));
}

TEST(ProcMemInfo, WssTest) {
    ProcMemInfo proc_mem(pid, true);
    const MemUsage& wss = proc_mem.Wss();
    EXPECT_GT(wss.vss, 0);
}

TEST(ProcMemInfo, SmapsErrorTest) {
    ProcMemInfo proc_mem(-1);
    EXPECT_TRUE(proc_mem.Smaps("").empty());

    ProcMemInfo proc_mem_valid(pid);
    EXPECT_TRUE(proc_mem_valid.Smaps("/nonexistent/path").empty());
}

TEST(ProcMemInfo, PreadErrorTest) {
    ProcMemInfo proc_mem(pid);
    Vma invalid_vma = {0x7fffffffffff0000, 0x7fffffffffff1000, 0, 0, "", 0, false};
    EXPECT_FALSE(proc_mem.FillInVmaStats(invalid_vma));

    TemporaryFile tf;
    ASSERT_TRUE(::android::base::WriteStringToFile(
            "7fffffffffff0000-7fffffffffff1000 rw-p 0000 00:00 0 [anon]\n", tf.path));
    EXPECT_TRUE(proc_mem.Smaps(tf.path, true, true).empty());
}

TEST(ProcMemInfo, PageMapPreadErrorTest) {
    ProcMemInfo proc_mem(pid);
    std::vector<uint64_t> pagemap;
    // 0x7fffffffffff0000 is an unmapped high userspace address.
    // PageMap (which reads pagemap) for it should fail.
    Vma invalid_vma = {0x7fffffffffff0000, 0x7fffffffffff1000, 0, 0, "", 0, false};
    EXPECT_FALSE(proc_mem.PageMap(invalid_vma, &pagemap));
}
