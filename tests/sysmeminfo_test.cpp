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

#ifdef __ANDROID__
#include <android/api-level.h>
#endif
#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#include <meminfo/sysmeminfo.h>
#include <vintf/VintfObject.h>

#include <android-base/file.h>
#include <android-base/properties.h>
#include <android-base/stringprintf.h>

#include <meminfo_private.h>

#include "test_utils.h"

using namespace android::meminfo;
using android::vintf::KernelVersion;
using android::vintf::RuntimeInfo;
using android::vintf::VintfObject;

namespace fs = std::filesystem;


enum {
    MEMINFO_TOTAL,
    MEMINFO_FREE,
    MEMINFO_BUFFERS,
    MEMINFO_CACHED,
    MEMINFO_SHMEM,
    MEMINFO_SLAB,
    MEMINFO_SLAB_RECLAIMABLE,
    MEMINFO_SLAB_UNRECLAIMABLE,
    MEMINFO_SWAP_TOTAL,
    MEMINFO_SWAP_FREE,
    MEMINFO_ZRAM_TOTAL,
    MEMINFO_MAPPED,
    MEMINFO_VMALLOC_USED,
    MEMINFO_PAGE_TABLES,
    MEMINFO_KERNEL_STACK,
    MEMINFO_KRECLAIMABLE,
    MEMINFO_ACTIVE,
    MEMINFO_INACTIVE,
    MEMINFO_UNEVICTABLE,
    MEMINFO_AVAILABLE,
    MEMINFO_ACTIVE_ANON,
    MEMINFO_INACTIVE_ANON,
    MEMINFO_ACTIVE_FILE,
    MEMINFO_INACTIVE_FILE,
    MEMINFO_CMA_TOTAL,
    MEMINFO_CMA_FREE,
    MEMINFO_SWAP_CACHED,
    MEMINFO_SEC_PAGE_TABLES,
    MEMINFO_PERCPU,
    MEMINFO_COUNT
};

TEST(SysMemInfo, TestSysMemInfoFile) {
    std::string meminfo = R"meminfo(MemTotal:        3019740 kB
MemFree:         1809728 kB
MemAvailable:    2546560 kB
Buffers:           54736 kB
Cached:           776052 kB
SwapCached:        29252 kB
Active:           445856 kB
Inactive:         459092 kB
Active(anon):      78492 kB
Inactive(anon):     2240 kB
Active(file):     367364 kB
Inactive(file):   456852 kB
Unevictable:        3096 kB
Mlocked:            3096 kB
SwapTotal:         32768 kB
SwapFree:           4096 kB
Dirty:                32 kB
Writeback:             0 kB
AnonPages:         74988 kB
Mapped:            62624 kB
Shmem:              4020 kB
KReclaimable:      87324 kB
Slab:              86464 kB
SReclaimable:      44432 kB
SUnreclaim:        42032 kB
KernelStack:        4880 kB
PageTables:         2900 kB
SecPageTables:        56 kB
NFS_Unstable:          0 kB
Bounce:                0 kB
WritebackTmp:          0 kB
CommitLimit:     1509868 kB
Committed_AS:      80296 kB
VmallocTotal:   263061440 kB
VmallocUsed:       65536 kB
VmallocChunk:          0 kB
Percpu:            18432 kB
AnonHugePages:      6144 kB
ShmemHugePages:        0 kB
ShmemPmdMapped:        0 kB
CmaTotal:         131072 kB
CmaFree:          130380 kB
HugePages_Total:       0
HugePages_Free:        0
HugePages_Rsvd:        0
HugePages_Surp:        0
Hugepagesize:       2048 kB)meminfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(meminfo, tf.fd));

    SysMemInfo mi;
    ASSERT_TRUE(mi.ReadMemInfo(tf.path));
    EXPECT_EQ(mi.mem_total_kb(), 3019740);
    EXPECT_EQ(mi.mem_free_kb(), 1809728);
    EXPECT_EQ(mi.mem_buffers_kb(), 54736);
    EXPECT_EQ(mi.mem_cached_kb(), 776052);
    EXPECT_EQ(mi.mem_shmem_kb(), 4020);
    EXPECT_EQ(mi.mem_slab_kb(), 86464);
    EXPECT_EQ(mi.mem_slab_reclaimable_kb(), 44432);
    EXPECT_EQ(mi.mem_slab_unreclaimable_kb(), 42032);
    EXPECT_EQ(mi.mem_swap_kb(), 32768);
    EXPECT_EQ(mi.mem_swap_free_kb(), 4096);
    EXPECT_EQ(mi.mem_mapped_kb(), 62624);
    EXPECT_EQ(mi.mem_vmalloc_used_kb(), 65536);
    EXPECT_EQ(mi.mem_page_tables_kb(), 2900);
    EXPECT_EQ(mi.mem_kernel_stack_kb(), 4880);
    EXPECT_EQ(mi.mem_kreclaimable_kb(), 87324);
    EXPECT_EQ(mi.mem_active_kb(), 445856);
    EXPECT_EQ(mi.mem_inactive_kb(), 459092);
    EXPECT_EQ(mi.mem_unevictable_kb(), 3096);
    EXPECT_EQ(mi.mem_available_kb(), 2546560);
    EXPECT_EQ(mi.mem_active_anon_kb(), 78492);
    EXPECT_EQ(mi.mem_inactive_anon_kb(), 2240);
    EXPECT_EQ(mi.mem_active_file_kb(), 367364);
    EXPECT_EQ(mi.mem_inactive_file_kb(), 456852);
    EXPECT_EQ(mi.mem_cma_total_kb(), 131072);
    EXPECT_EQ(mi.mem_cma_free_kb(), 130380);
    EXPECT_EQ(mi.mem_swap_cached_kb(), 29252);
    EXPECT_EQ(mi.mem_sec_page_tables_kb(), 56);
    EXPECT_EQ(mi.mem_percpu_kb(), 18432);
}

TEST(SysMemInfo, TestEmptyFile) {
    TemporaryFile tf;
    std::string empty_string = "";
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(empty_string, tf.fd));

    SysMemInfo mi;
    EXPECT_TRUE(mi.ReadMemInfo(tf.path));
    EXPECT_EQ(mi.mem_total_kb(), 0);
}

TEST(SysMemInfo, TestZramCompacted) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    // Redirect to consolidated mock sysfs zram0 containing stashed mm_stat
    std::string zram_mmstat_dir = exec_dir + "/testdata/sys/block/zram0";
    SysMemInfo mi;
    ASSERT_EQ(mi.mem_compacted_kb(zram_mmstat_dir.c_str()), 116086);
}

TEST(SysMemInfo, TestZramTotal) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();

    SysMemInfo mi;
    // Redirect to consolidated mock sysfs zram0 containing stashed mm_stat
    std::string zram_mmstat_dir = exec_dir + "/testdata/sys/block/zram0";
    EXPECT_EQ(mi.mem_zram_kb(zram_mmstat_dir.c_str()), 30504);

    // Redirect to consolidated mock sysfs zram1 containing stashed mem_used_total fallback
    std::string zram_memused_dir = exec_dir + "/testdata/sys/block/zram1";
    EXPECT_EQ(mi.mem_zram_kb(zram_memused_dir.c_str()), 30504);
}

TEST(SysMemInfo, TestZramGlobal) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string original_sysfs = get_sysfs_dir();
    // Redirect global sysfs path to our mock directory to verify multi-device Zram
    // parsing (zram0 using mm_stat and zram1 falling back to mem_used_total) without
    // relying on live device /sys state.
    set_sysfs_dir(exec_dir + "/testdata/sys");

    SysMemInfo mi;
    EXPECT_EQ(mi.mem_zram_kb(), 61008);        // zram0 (30504) + zram1 (30504)
    EXPECT_EQ(mi.mem_compacted_kb(), 116086);  // zram0 compacted (116086) + zram1 (0)

    set_sysfs_dir(original_sysfs);
}

TEST(SysMemInfo, TestReadVmallocInfoDefaultPath) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string original_procfs = get_procfs_dir();
    // Redirect global procfs path to verify ReadVmallocInfo parsing using the default
    // path "/proc/vmallocinfo" redirected to our stashed mock file.
    set_procfs_dir(exec_dir + "/testdata/proc");

    EXPECT_EQ(ReadVmallocInfo(), 103292928);

    set_procfs_dir(original_procfs);
}

TEST(SysMemInfo, TestZramWithTags) {
    std::string meminfo = R"meminfo(MemTotal:        3019740 kB
MemFree:         1809728 kB
MemAvailable:    2546560 kB
Buffers:           54736 kB
Cached:           776052 kB
SwapCached:        29252 kB
Active:           445856 kB
Inactive:         459092 kB
Active(anon):      78492 kB
Inactive(anon):     2240 kB
Active(file):     367364 kB
Inactive(file):   456852 kB
Unevictable:        3096 kB
Mlocked:            3096 kB
SwapTotal:         32768 kB
SwapFree:           4096 kB
Dirty:                32 kB
Writeback:             0 kB
AnonPages:         74988 kB
Mapped:            62624 kB
Shmem:              4020 kB
KReclaimable:      87324 kB
Slab:              86464 kB
SReclaimable:      44432 kB
SUnreclaim:        42032 kB
KernelStack:        4880 kB
PageTables:         2900 kB
SecPageTables:        56 kB
NFS_Unstable:          0 kB
Bounce:                0 kB
WritebackTmp:          0 kB
CommitLimit:     1509868 kB
Committed_AS:      80296 kB
VmallocTotal:   263061440 kB
VmallocUsed:       65536 kB
VmallocChunk:          0 kB
Percpu:            18432 kB
AnonHugePages:      6144 kB
ShmemHugePages:        0 kB
ShmemPmdMapped:        0 kB
CmaTotal:         131072 kB
CmaFree:          130380 kB
HugePages_Total:       0
HugePages_Free:        0
HugePages_Rsvd:        0
HugePages_Surp:        0
Hugepagesize:       2048 kB)meminfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(meminfo, tf.fd));
    std::string file = std::string(tf.path);
    std::vector<uint64_t> mem;
    std::vector<std::string_view> tags(SysMemInfo::kDefaultSysMemInfoTags.begin(),
                                       SysMemInfo::kDefaultSysMemInfoTags.end());
    auto it = tags.begin();
    tags.insert(it + MEMINFO_ZRAM_TOTAL, "Zram:");
    SysMemInfo mi;

    // Read system memory info
    mem.resize(tags.size());
    EXPECT_TRUE(mi.ReadMemInfo(tags.size(), tags.data(), mem.data(), file.c_str()));
    EXPECT_EQ(mem[MEMINFO_TOTAL], 3019740);
    EXPECT_EQ(mem[MEMINFO_FREE], 1809728);
    EXPECT_EQ(mem[MEMINFO_BUFFERS], 54736);
    EXPECT_EQ(mem[MEMINFO_CACHED], 776052);
    EXPECT_EQ(mem[MEMINFO_SHMEM], 4020);
    EXPECT_EQ(mem[MEMINFO_SLAB], 86464);
    EXPECT_EQ(mem[MEMINFO_SLAB_RECLAIMABLE], 44432);
    EXPECT_EQ(mem[MEMINFO_SLAB_UNRECLAIMABLE], 42032);
    EXPECT_EQ(mem[MEMINFO_SWAP_TOTAL], 32768);
    EXPECT_EQ(mem[MEMINFO_SWAP_FREE], 4096);
    EXPECT_EQ(mem[MEMINFO_MAPPED], 62624);
    EXPECT_EQ(mem[MEMINFO_VMALLOC_USED], 65536);
    EXPECT_EQ(mem[MEMINFO_PAGE_TABLES], 2900);
    EXPECT_EQ(mem[MEMINFO_KERNEL_STACK], 4880);
    EXPECT_EQ(mem[MEMINFO_KRECLAIMABLE], 87324);
    EXPECT_EQ(mem[MEMINFO_ACTIVE], 445856);
    EXPECT_EQ(mem[MEMINFO_INACTIVE], 459092);
    EXPECT_EQ(mem[MEMINFO_UNEVICTABLE], 3096);
    EXPECT_EQ(mem[MEMINFO_AVAILABLE], 2546560);
    EXPECT_EQ(mem[MEMINFO_ACTIVE_ANON], 78492);
    EXPECT_EQ(mem[MEMINFO_INACTIVE_ANON], 2240);
    EXPECT_EQ(mem[MEMINFO_ACTIVE_FILE], 367364);
    EXPECT_EQ(mem[MEMINFO_INACTIVE_FILE], 456852);
    EXPECT_EQ(mem[MEMINFO_CMA_TOTAL], 131072);
    EXPECT_EQ(mem[MEMINFO_CMA_FREE], 130380);
    EXPECT_EQ(mem[MEMINFO_SWAP_CACHED], 29252);
    EXPECT_EQ(mem[MEMINFO_SEC_PAGE_TABLES], 56);
    EXPECT_EQ(mem[MEMINFO_PERCPU], 18432);
}

TEST(SysMemInfo, TestVmallocInfoNoMemory) {
    std::string vmallocinfo =
            R"vmallocinfo(0x0000000000000000-0x0000000000000000   69632 of_iomap+0x78/0xb0 phys=17a00000 ioremap
0x0000000000000000-0x0000000000000000    8192 of_iomap+0x78/0xb0 phys=b220000 ioremap
0x0000000000000000-0x0000000000000000    8192 of_iomap+0x78/0xb0 phys=17c90000 ioremap
0x0000000000000000-0x0000000000000000    8192 of_iomap+0x78/0xb0 phys=17ca0000 ioremap)vmallocinfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(vmallocinfo, tf.fd));
    std::string file = std::string(tf.path);

    EXPECT_EQ(ReadVmallocInfo(file.c_str()), 0);
}

TEST(SysMemInfo, TestVmallocInfoKernel) {
    std::string vmallocinfo =
            R"vmallocinfo(0x0000000000000000-0x0000000000000000    8192 drm_property_create_blob+0x44/0xec pages=1 vmalloc)vmallocinfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(vmallocinfo, tf.fd));
    std::string file = std::string(tf.path);

    EXPECT_EQ(ReadVmallocInfo(file.c_str()), getpagesize());
}

TEST(SysMemInfo, TestVmallocInfoModule) {
    std::string vmallocinfo =
            R"vmallocinfo(0x0000000000000000-0x0000000000000000   28672 pktlog_alloc_buf+0xc4/0x15c [wlan] pages=6 vmalloc)vmallocinfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(vmallocinfo, tf.fd));
    std::string file = std::string(tf.path);

    EXPECT_EQ(ReadVmallocInfo(file.c_str()), 6 * getpagesize());
}

TEST(SysMemInfo, TestVmallocInfoAll) {
    std::string vmallocinfo =
            R"vmallocinfo(0x0000000000000000-0x0000000000000000   69632 of_iomap+0x78/0xb0 phys=17a00000 ioremap
0x0000000000000000-0x0000000000000000    8192 of_iomap+0x78/0xb0 phys=b220000 ioremap
0x0000000000000000-0x0000000000000000    8192 of_iomap+0x78/0xb0 phys=17c90000 ioremap
0x0000000000000000-0x0000000000000000    8192 of_iomap+0x78/0xb0 phys=17ca0000 ioremap
0x0000000000000000-0x0000000000000000    8192 drm_property_create_blob+0x44/0xec pages=1 vmalloc
0x0000000000000000-0x0000000000000000   28672 pktlog_alloc_buf+0xc4/0x15c [wlan] pages=6 vmalloc)vmallocinfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(vmallocinfo, tf.fd));
    std::string file = std::string(tf.path);

    EXPECT_EQ(ReadVmallocInfo(file.c_str()), 7 * getpagesize());
}

class GpuMemTest : public ::testing::Test {
  protected:
    void SetUp() override {
#ifdef __ANDROID__
        if (android::base::GetIntProperty("ro.vendor.api_level", 0) < __ANDROID_API_S__) {
            GTEST_SKIP() << "Skipping: Vendor API level is below S";
        }
        // NOTE: The GPU memory tests require kernel version >= 5.4 to run successfully,
        // as BPF total map support is missing on older kernels.
#else
        GTEST_SKIP() << "Skipping: GPU BPF maps not available on host";
#endif
    }
};

TEST_F(GpuMemTest, TestReadGpuTotalUsageKb) {
    uint64_t size;
    ASSERT_TRUE(ReadGpuTotalUsageKb(&size));
    EXPECT_TRUE(size >= 0);
}

TEST_F(GpuMemTest, TestReadPerProcessGpuMem) {
    std::unordered_map<uint32_t, uint64_t> out;
    ASSERT_TRUE(ReadPerProcessGpuMem(&out));
}

TEST_F(GpuMemTest, TestReadPerProcessGpuMemNullptr) {
    ASSERT_FALSE(ReadPerProcessGpuMem(nullptr));
}

TEST_F(GpuMemTest, TestReadProcessGpuUsageKb) {
    uint64_t size;
    ASSERT_TRUE(ReadProcessGpuUsageKb(0, 0, &size));
}

TEST_F(GpuMemTest, TestReadProcessGpuUsageKbNullptr) {
    ASSERT_TRUE(ReadProcessGpuUsageKb(0, 0, nullptr));
}

class CmaSysfsStats : public ::testing::Test {
  public:
    virtual void SetUp() {
        fs::current_path(fs::temp_directory_path());
        cma_sysfs_stats_path = fs::current_path() / "cma_sysfs_stats";
        ASSERT_TRUE(fs::create_directory(cma_sysfs_stats_path));
        test_region_path = cma_sysfs_stats_path / "test_region";
        ASSERT_TRUE(fs::create_directory(test_region_path));
    }
    virtual void TearDown() {
        fs::remove_all(test_region_path);
        fs::remove_all(cma_sysfs_stats_path);
    }

    fs::path test_region_path;
    fs::path cma_sysfs_stats_path;
};

TEST_F(CmaSysfsStats, TestReadKernelCmaUsageKb) {
    auto pages_allocated_success_path = test_region_path / "alloc_pages_success";
    const std::string pages_allocated_success = "8";
    ASSERT_TRUE(android::base::WriteStringToFile(pages_allocated_success,
                                                 pages_allocated_success_path));

    auto pages_released_success_path = test_region_path / "release_pages_success";
    const std::string pages_released_success = "4";
    ASSERT_TRUE(
            android::base::WriteStringToFile(pages_released_success, pages_released_success_path));

    uint64_t size;
    ASSERT_TRUE(ReadKernelCmaUsageKb(&size, cma_sysfs_stats_path));
    ASSERT_EQ(size, (4 * getpagesize()) / 1024);
}

TEST(SysMemInfo, TestReadKernelCmaUsageKbDefault) {
    SUPPRESS_EXPECTED_LOGS();
    uint64_t size = 0;
    // Call to verify it completes successfully (passes or fails based on kernel
    // features, doesn't crash).
    ReadKernelCmaUsageKb(&size);
}

class DmabufHeapStats : public ::testing::Test {
  public:
    virtual void SetUp() {
        fs::current_path(fs::temp_directory_path());
        sysfs_buffer_stats_path = fs::current_path() / "buffers";
        ASSERT_TRUE(fs::create_directory(sysfs_buffer_stats_path));
        heap_root_path = fs::current_path() / "dma_heap";
        ASSERT_TRUE(fs::create_directory(heap_root_path));
    }
    virtual void TearDown() {
        fs::remove_all(sysfs_buffer_stats_path);
        fs::remove_all(heap_root_path);
    }

    fs::path sysfs_buffer_stats_path;
    fs::path heap_root_path;
};

TEST_F(DmabufHeapStats, TestDmabufHeapTotalExportedKb) {
    using android::base::StringPrintf;
    uint64_t size;

    auto system_heap_path = heap_root_path / "system";
    ASSERT_TRUE(android::base::WriteStringToFile("test", system_heap_path));

    for (unsigned int inode_number = 74831; inode_number < 74841; inode_number++) {
        auto buffer_path = sysfs_buffer_stats_path / StringPrintf("%u", inode_number);
        ASSERT_TRUE(fs::create_directories(buffer_path));

        auto buffer_size_path = buffer_path / "size";
        const std::string buffer_size = "4096";
        ASSERT_TRUE(android::base::WriteStringToFile(buffer_size, buffer_size_path));

        auto exp_name_path = buffer_path / "exporter_name";
        const std::string exp_name = inode_number % 2 ? "system" : "other";
        ASSERT_TRUE(android::base::WriteStringToFile(exp_name, exp_name_path));
    }

    // This version of the API with path args is now test-only
    ASSERT_TRUE(ReadDmabufHeapTotalExportedKb(&size, heap_root_path, sysfs_buffer_stats_path));
    ASSERT_EQ(size, 20);
}

TEST(SysMemInfo, TestReadDmabufHeapTotalExportedKbDefault) {
    SUPPRESS_EXPECTED_LOGS();
    uint64_t size = 0;
#ifdef __ANDROID__
    EXPECT_TRUE(ReadDmabufHeapTotalExportedKb(&size));
#else
    EXPECT_FALSE(ReadDmabufHeapTotalExportedKb(&size));
#endif
}

TEST(SysMemInfo, TestReadDmaBufHeapPoolsSizeKb) {
    std::string total_pools_kb = R"total_pools_kb(416)total_pools_kb";
    uint64_t size;

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(total_pools_kb, tf.fd));
    std::string file = std::string(tf.path);

    ASSERT_TRUE(ReadDmabufHeapPoolsSizeKb(&size, file));
    EXPECT_EQ(size, 416);
}

TEST(SysMemInfo, TestReadSlabInfoDefault) {
    SUPPRESS_EXPECTED_LOGS();
    std::unordered_map<std::string, SlabCacheStats> slab_cache_stats;
#ifdef __ANDROID__
    EXPECT_TRUE(ReadSlabInfo(&slab_cache_stats));
#else
    bool expected = (getuid() == 0) && (access("/proc/slabinfo", R_OK) == 0);
    EXPECT_EQ(ReadSlabInfo(&slab_cache_stats), expected);
#endif
}

TEST(SysMemInfo, TestReadSlabInfo) {
    std::string slabinfo = R"slabinfo(slabinfo - version: 2.1
# name            <active_objs> <num_objs> <objsize> <objperslab> <pagesperslab> : tunables <limit> <batchcount> <sharedfactor> : slabdata <active_slabs> <num_slabs> <sharedavail>
kmalloc-64        439896 443904     64   64    1 : tunables    0    0    0 : slabdata   6936   6936      0
kmalloc-192        43803  45045    192   21    1 : tunables    0    0    0 : slabdata   2145   2145      0
kmalloc-128        60421  63328    128   32    1 : tunables    0    0    0 : slabdata   1979   1979      0
)slabinfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(slabinfo, tf.fd));
    std::string file = std::string(tf.path);

    int page_size = getpagesize();
    std::unordered_map<std::string, SlabCacheStats> slab_cache_stats;
    ASSERT_TRUE(ReadSlabInfo(&slab_cache_stats, file));
    ASSERT_EQ(slab_cache_stats.size(), 3);
    ASSERT_EQ(slab_cache_stats["kmalloc-64"].totalMemUsageKb, (page_size * 1 * 6936) / 1024);
    ASSERT_EQ(slab_cache_stats["kmalloc-128"].totalMemUsageKb, (page_size * 1 * 1979) / 1024);
    ASSERT_EQ(slab_cache_stats["kmalloc-192"].totalMemUsageKb, (page_size * 1 * 2145) / 1024);
}

TEST(SysMemInfo, TestReadSlabInfoBadVersion) {
    SUPPRESS_EXPECTED_LOGS();
    std::string slabinfo = R"slabinfo(slabinfo - version: 2.2
# name            <active_objs> <num_objs> <objsize> <objperslab> <pagesperslab> : tunables <limit> <batchcount> <sharedfactor> : slabdata <active_slabs> <num_slabs> <sharedavail>
kmalloc-64        439896 443904     64   64    1 : tunables    0    0    0 : slabdata   6936   6936      0
kmalloc-192        43803  45045    192   21    1 : tunables    0    0    0 : slabdata   2145   2145      0
kmalloc-128        60421  63328    128   32    1 : tunables    0    0    0 : slabdata   1979   1979      0
)slabinfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(slabinfo, tf.fd));
    std::string file = std::string(tf.path);

    std::unordered_map<std::string, SlabCacheStats> slab_cache_stats;
    ASSERT_FALSE(ReadSlabInfo(&slab_cache_stats, file));
}

TEST(SysMemInfo, TestReadSlabInfoDuplicateSlabs) {
    std::string slabinfo = R"slabinfo(slabinfo - version: 2.1
# name            <active_objs> <num_objs> <objsize> <objperslab> <pagesperslab> : tunables <limit> <batchcount> <sharedfactor> : slabdata <active_slabs> <num_slabs> <sharedavail>
kmalloc-64        439896 443904     64   64    1 : tunables    0    0    0 : slabdata   6936   6936      0
kmalloc-64         43803  45045    192   21    1 : tunables    0    0    0 : slabdata   2145   2145      0
kmalloc-128        60421  63328    128   32    1 : tunables    0    0    0 : slabdata   1979   1979      0
)slabinfo";

    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(slabinfo, tf.fd));
    std::string file = std::string(tf.path);

    int page_size = getpagesize();
    std::unordered_map<std::string, SlabCacheStats> slab_cache_stats;
    ASSERT_TRUE(ReadSlabInfo(&slab_cache_stats, file));
    ASSERT_EQ(slab_cache_stats.size(), 2);
    ASSERT_EQ(slab_cache_stats["kmalloc-64"].totalMemUsageKb,
              (page_size * 1 * (6936 + 2145)) / 1024);
    ASSERT_EQ(slab_cache_stats["kmalloc-128"].totalMemUsageKb, (page_size * 1 * 1979) / 1024);
}

TEST(SysMemInfo, TestReadSlabInfoEmptyFile) {
    SUPPRESS_EXPECTED_LOGS();
    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    std::string file = std::string(tf.path);

    std::unordered_map<std::string, SlabCacheStats> slab_cache_stats;
    // Verifies that reading an empty file fails gracefully and doesn't leak memory
    // This exercises the getline() failure path when reading the header.
    ASSERT_FALSE(ReadSlabInfo(&slab_cache_stats, file));
}

TEST(SysMemInfo, TestReadSlabInfoMalformedHeader) {
    SUPPRESS_EXPECTED_LOGS();
    std::string slabinfo = "slabinfo - version: 2\n";
    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(slabinfo, tf.fd));
    std::string file = std::string(tf.path);

    std::unordered_map<std::string, SlabCacheStats> slab_cache_stats;
    // Verifies that a malformed header is rejected and memory is freed.
    ASSERT_FALSE(ReadSlabInfo(&slab_cache_stats, file));
}

TEST(SysMemInfo, TestReadSlabInfoOnlyHeader) {
    std::string slabinfo = "slabinfo - version: 2.1\n";
    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(slabinfo, tf.fd));
    std::string file = std::string(tf.path);

    std::unordered_map<std::string, SlabCacheStats> slab_cache_stats;
    // Verifies that a file with only a header fails gracefully when trying to read the second line.
    ASSERT_FALSE(ReadSlabInfo(&slab_cache_stats, file));
}

// Verifies the ReadMemInfo overload that outputs to a std::vector of uint64_t.
TEST(SysMemInfo, TestReadMemInfoVectorOverload) {
    std::string meminfo = R"meminfo(MemTotal:        3019740 kB
MemFree:         1809728 kB
)meminfo";
    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(meminfo, tf.fd));

    SysMemInfo mi;
    std::vector<uint64_t> mem;
    ASSERT_TRUE(mi.ReadMemInfo(&mem, tf.path));

    // Verify that the vector size matches default tags size and correct values are loaded
    ASSERT_EQ(mem.size(), SysMemInfo::kDefaultSysMemInfoTags.size());
    EXPECT_EQ(mem[MEMINFO_TOTAL], 3019740);
    EXPECT_EQ(mem[MEMINFO_FREE], 1809728);
}

// Verifies the SysMemInfo::ReadVmallocInfo member function.
TEST(SysMemInfo, TestReadVmallocInfoMember) {
    std::string exec_dir = ::android::base::GetExecutableDirectory();
    std::string original_procfs = get_procfs_dir();
    set_procfs_dir(exec_dir + "/testdata/proc");

    SysMemInfo mi;
    uint64_t vmalloc_used = mi.ReadVmallocInfo();
    EXPECT_EQ(vmalloc_used, 103292928);

    set_procfs_dir(original_procfs);
}

// Verifies that ReadMemInfo fails gracefully when given a nonexistent path.
TEST(SysMemInfo, TestReadMemInfoInvalidPath) {
    SUPPRESS_EXPECTED_LOGS();
    SysMemInfo mi;
    // Passing a nonexistent path should return false
    ASSERT_FALSE(mi.ReadMemInfo("/nonexistent/path"));
}

// Verifies that ReadMemInfo fails gracefully when trying to read a directory path.
TEST(SysMemInfo, TestReadMemInfoDirectoryPath) {
    SUPPRESS_EXPECTED_LOGS();
    SysMemInfo mi;
    // Reading from a directory path should cause read() to return -1, returning false gracefully
    ASSERT_FALSE(mi.ReadMemInfo("/proc"));
}

// Verifies that ReadMemInfo fails gracefully when a matched tag contains malformed/unparseable
// values.
TEST(SysMemInfo, TestReadMemInfoMalformedLine) {
    SUPPRESS_EXPECTED_LOGS();
    std::string meminfo = "MemTotal:   invalid_value kB\n";
    TemporaryFile tf;
    ASSERT_TRUE(tf.fd != -1);
    ASSERT_TRUE(::android::base::WriteStringToFd(meminfo, tf.fd));

    SysMemInfo mi;
    // Parsing a matched tag with a non-numeric value should fail early and return false
    ASSERT_FALSE(mi.ReadMemInfo(tf.path));
}

// Verifies that Zram discovery fails gracefully when both memory status files are missing.
TEST(SysMemInfo, TestMemZramDeviceMissingStatusFiles) {
    SUPPRESS_EXPECTED_LOGS();
    TemporaryDir td;
    SysMemInfo mi;
    // Directory contains neither mm_stat nor mem_used_total, should return 0
    EXPECT_EQ(mi.mem_zram_kb(td.path), 0);
}

// Verifies that Zram discovery fails gracefully when mm_stat is malformed.
TEST(SysMemInfo, TestMemZramDeviceMalformedMmStat) {
    SUPPRESS_EXPECTED_LOGS();
    TemporaryDir td;
    std::string mm_stat_path = std::string(td.path) + "/mm_stat";
    // mm_stat has only 2 values instead of 3, parsing should fail
    ASSERT_TRUE(::android::base::WriteStringToFile("100 200", mm_stat_path));

    SysMemInfo mi;
    EXPECT_EQ(mi.mem_zram_kb(td.path), 0);
}

// Verifies that Zram discovery fails gracefully when mem_used_total is malformed/overflows.
TEST(SysMemInfo, TestMemZramDeviceMalformedMemUsedTotal) {
    SUPPRESS_EXPECTED_LOGS();
    TemporaryDir td;
    std::string mem_used_total_path = std::string(td.path) + "/mem_used_total";
    // mem_used_total contains a malformed value, causing parsing to return 0
    ASSERT_TRUE(::android::base::WriteStringToFile("invalid_value", mem_used_total_path));

    SysMemInfo mi;
    EXPECT_EQ(mi.mem_zram_kb(td.path), 0);
}
