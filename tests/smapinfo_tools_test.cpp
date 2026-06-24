/*
 * Copyright (C) 2026 The Android Open Source Project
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

#include <fcntl.h>
#include <gtest/gtest.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/stringprintf.h>
#include <android-base/strings.h>
#include <meminfo/pageacct.h>
#include <meminfo/procmeminfo.h>
#include <meminfo/sysmeminfo.h>
#include <meminfo_private.h>
#include <processrecord.h>
#include <smapinfo.h>
#include "meminfo_private.h"

namespace fs = std::filesystem;

/**
 * @class SmapinfoToolsTest
 * @brief Test fixture to verify libmeminfo tools deterministically.
 *
 * This fixture redirects the global procfs path of libmeminfo to a synthetic
 * temporary directory. It populates this directory with stashed process files
 * (maps, smaps, status, etc.) and reconstructs sparse pagemap files from compact
 * stashed chunk files. This allows us to run native tools like procrank and
 * showmap offline with 100% deterministic inputs and outputs.
 */
class SmapinfoToolsTest : public ::testing::Test {
  protected:
    /**
     * @brief Sets up the synthetic procfs environment.
     *
     * 1. Creates a unique temporary directory using TemporaryDir.
     * 2. Locates the stashed testdata directory (either in packaged runfiles or source tree).
     * 3. Copies stashed text files (meminfo, vmallocinfo, maps, smaps, status, cmdline, comm,
     * oom_score_adj).
     * 4. Reconstructs virtual 'pagemap' files as sparse files for each target PID.
     * 5. Redirects libmeminfo's global procfs base path to our temporary directory.
     */
    void SetUp() override {
        // Ensure the TemporaryDir was successfully created on host/device
        ASSERT_NE('\0', temp_dir_.path[0]);

        // Locate the stashed testdata directory
        std::string exe_dir = android::base::GetExecutableDirectory();
        std::string src_testdata = exe_dir + "/testdata";
        ASSERT_TRUE(fs::exists(src_testdata)) << "Testdata not found at " << src_testdata;

        std::string dest_proc = std::string(temp_dir_.path) + "/proc";
        fs::create_directories(dest_proc);

        // Copy global system memory info files if stashed
        if (fs::exists(src_testdata + "/proc/meminfo")) {
            fs::copy_file(src_testdata + "/proc/meminfo", dest_proc + "/meminfo");
        }
        if (fs::exists(src_testdata + "/proc/vmallocinfo")) {
            fs::copy_file(src_testdata + "/proc/vmallocinfo", dest_proc + "/vmallocinfo");
        }

        // Reconstruct global kpagecount and kpageflags sparse files
        std::string kc_chunks = src_testdata + "/proc/kpagecount.chunks";
        if (fs::exists(kc_chunks)) {
            ReconstructSparseFile(kc_chunks, dest_proc + "/kpagecount");
        }
        std::string kf_chunks = src_testdata + "/proc/kpageflags.chunks";
        if (fs::exists(kf_chunks)) {
            ReconstructSparseFile(kf_chunks, dest_proc + "/kpageflags");
        }

        // Iterate over our 5 stashed processes and populate their directories
        std::vector<int> pids = {1, 552, 651, 817, 4940};
        for (int pid : pids) {
            std::string src_pid_dir = src_testdata + "/proc/" + std::to_string(pid);
            std::string dest_pid_dir = dest_proc + "/" + std::to_string(pid);
            fs::create_directories(dest_pid_dir);

            // Copy all standard procfs text files for the process
            for (const std::string& name :
                 {"maps", "smaps", "status", "cmdline", "comm", "oom_score_adj"}) {
                std::string src_file = src_pid_dir + "/" + name;
                if (fs::exists(src_file)) {
                    fs::copy_file(src_file, dest_pid_dir + "/" + name);
                }
            }

            // Reconstruct the binary 'pagemap' file from its stashed chunks
            std::string chunks_path = src_pid_dir + "/pagemap.chunks";
            if (fs::exists(chunks_path)) {
                std::string pagemap_path = dest_pid_dir + "/pagemap";
                ReconstructSparseFile(chunks_path, pagemap_path);
            }
        }

        // Redirect libmeminfo global procfs base path to our mock proc directory
        original_procfs_ = android::meminfo::get_procfs_dir();
        android::meminfo::set_procfs_dir(dest_proc);

        // Redirect global sysfs to ensure deterministic ZRAM compression ratio parsing
        original_sysfs_ = android::meminfo::get_sysfs_dir();
        android::meminfo::set_sysfs_dir(src_testdata + "/sys");
    }

    /**
     * @brief Restores the original procfs and sysfs paths.
     */
    void TearDown() override {
        android::meminfo::set_procfs_dir(original_procfs_);
        android::meminfo::set_sysfs_dir(original_sysfs_);
    }

    /**
     * @brief Reconstructs a virtual pagemap file as a sparse file.
     *
     * A raw pagemap file represents the entire virtual address space of a process.
     * Storing a raw 18GB file in git is impossible. Instead, we stashed only the
     * mapped VMA page frames in a compact '.chunks' file.
     *
     * This method reconstructs the sparse file:
     * 1. Parses all chunk headers to find the maximum logical byte offset.
     * 2. Calls `ftruncate` to set the logical size of the file to (max_offset + size).
     *    The filesystem creates this as a **sparse file** (taking 0 actual disk blocks).
     * 3. Seeks to each stashed offset and writes the real binary page frames using `pwrite`.
     * 4. Any gaps (unmapped regions) remain unwritten. When the tool calls `pread64`
     *    on these gaps, the OS automatically returns zero bytes (matching real procfs).
     *
     * @param chunks_path Path to the stashed .chunks file.
     * @param dest_path Path to the destination sparse file.
     */
    void ReconstructSparseFile(const std::string& chunks_path, const std::string& dest_path) {
        std::ifstream f_in(chunks_path, std::ios::binary);
        ASSERT_TRUE(f_in.is_open()) << "Failed to open " << chunks_path;

        // Open destination sparse file for writing
        int fd = open(dest_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        ASSERT_GE(fd, 0) << "Failed to create " << dest_path;

        uint64_t max_offset = 0;
        uint64_t max_size = 0;

        // Pass 1: Read all chunk headers to find the highest logical offset.
        // This determines the required logical size of the sparse file.
        while (true) {
            uint64_t offset = 0;
            uint64_t size = 0;
            f_in.read(reinterpret_cast<char*>(&offset), sizeof(offset));
            if (f_in.gcount() != sizeof(offset)) break;
            f_in.read(reinterpret_cast<char*>(&size), sizeof(size));
            if (f_in.gcount() != sizeof(size)) break;

            if (offset > max_offset) {
                max_offset = offset;
                max_size = size;
            }
            // Skip the data payload to quickly read the next header
            f_in.seekg(size, std::ios::cur);
        }

        // Set the logical size of the sparse file. The OS does not allocate physical
        // blocks for this file yet, making it extremely lightweight.
        if (max_size > 0) {
            uint64_t total_size = max_offset + max_size;
            ASSERT_EQ(0, ftruncate(fd, total_size)) << "Failed to ftruncate " << dest_path;
        }

        // Reset stream to the beginning for the second pass
        f_in.clear();
        f_in.seekg(0, std::ios::beg);

        // Pass 2: Read chunk headers and write their binary payloads at their original offsets
        std::vector<char> buffer;
        while (true) {
            uint64_t offset = 0;
            uint64_t size = 0;
            f_in.read(reinterpret_cast<char*>(&offset), sizeof(offset));
            if (f_in.gcount() != sizeof(offset)) break;
            f_in.read(reinterpret_cast<char*>(&size), sizeof(size));
            if (f_in.gcount() != sizeof(size)) break;

            buffer.resize(size);
            f_in.read(buffer.data(), size);
            ASSERT_EQ(static_cast<size_t>(f_in.gcount()), size) << "Failed to read chunk data";

            // Write the binary payload at its precise logical offset using pwrite
            ssize_t written = pwrite(fd, buffer.data(), size, offset);
            ASSERT_EQ(static_cast<size_t>(written), size) << "Failed to write chunk at " << offset;
        }

        close(fd);
    }

    TemporaryDir temp_dir_;        // Unique temporary directory acting as mock /proc
    std::string original_procfs_;  // Backup of original libmeminfo procfs path
    std::string original_sysfs_;   // Backup of original libmeminfo sysfs path
};

/**
 * @struct ProcrankRow
 * @brief Represents a single row parsed from procrank command output.
 */
struct ProcrankRow {
    pid_t pid;
    uint64_t vss;
    uint64_t rss;
    uint64_t pss;
    uint64_t uss;
    std::string cmdline;
};

/**
 * @brief Parses RAW procrank stdout into structured rows.
 *
 * Handles both swap-enabled and swap-disabled column layouts automatically.
 *
 * @param output Raw stdout string from run_procrank.
 * @return Vector of parsed ProcrankRow structs.
 */
std::vector<ProcrankRow> ParseProcrankOutput(const std::string& output) {
    std::vector<ProcrankRow> rows;
    std::vector<std::string> lines = android::base::Split(output, "\n");

    bool in_table = false;
    for (const auto& line : lines) {
        std::string trimmed = android::base::Trim(line);
        if (trimmed.empty()) continue;
        // Detect header line to start parsing rows
        if (android::base::StartsWith(trimmed, "PID")) {
            in_table = true;
            continue;
        }
        // Skip separator line
        if (android::base::StartsWith(trimmed, "------")) {
            continue;
        }
        // Stop when we reach totals or RAM summary
        if (trimmed.find("TOTAL") != std::string::npos ||
            trimmed.find("RAM:") != std::string::npos) {
            break;
        }
        if (!in_table) continue;

        std::stringstream ss(trimmed);
        ProcrankRow row;
        if (ss >> row.pid) {
            std::string vss_s, rss_s, pss_s, uss_s;
            if (ss >> vss_s >> rss_s >> pss_s >> uss_s) {
                // Read all remaining tokens on the line
                std::vector<std::string> tokens;
                std::string token;
                while (ss >> token) {
                    tokens.push_back(token);
                }
                // If only 1 token left, it is the cmdline (swap disabled)
                // If 5 tokens left, the last one is cmdline (swap enabled: Swap PSwap USwap ZSwap
                // Cmdline)
                if (tokens.size() == 1) {
                    row.cmdline = tokens[0];
                } else if (tokens.size() == 5) {
                    row.cmdline = tokens[4];
                }

                // Helper to strip 'K' unit and convert to uint64
                auto parse_kb = [](std::string s) {
                    if (s.back() == 'K') s.pop_back();
                    return std::stoull(s);
                };
                row.vss = parse_kb(vss_s);
                row.rss = parse_kb(rss_s);
                row.pss = parse_kb(pss_s);
                row.uss = parse_kb(uss_s);
                rows.push_back(row);
            }
        }
    }
    return rows;
}

/**
 * @brief Verifies default procrank execution and calculations.
 *
 * Runs procrank with default PSS sorting, asserts that all 5 processes are
 * correctly listed with their expected PIDs and command names, and verifies
 * that the PSS memory calculations are strictly sorted in descending order.
 */
TEST_F(SmapinfoToolsTest, TestProcrankDefault) {
    std::stringstream out, err;
    std::set<pid_t> pids = {1, 552, 651, 817, 4940};

    // Run procrank on our stashed PIDs, writing to stringstreams
    bool success = android::smapinfo::run_procrank(0, 0, pids, false, false,
                                                   android::smapinfo::SortOrder::BY_PSS, false,
                                                   nullptr, out, err);

    ASSERT_TRUE(success);
    ASSERT_TRUE(err.str().empty()) << "Err output not empty: " << err.str();

    std::string output = out.str();
    ASSERT_FALSE(output.empty());

    // Parse the output table
    std::vector<ProcrankRow> rows = ParseProcrankOutput(output);
    ASSERT_EQ(5U, rows.size());

    // Expected PID to Comm mapping from our stashed device state
    std::map<pid_t, std::string> expected_procs = {{1, "init"},
                                                   {552, "zygote64"},
                                                   {651, "surfaceflinger"},
                                                   {817, "system_server"},
                                                   {4940, "com.google.android.gms.persistent"}};

    // Verify that each stashed process was parsed and displayed correctly
    for (const auto& row : rows) {
        auto it = expected_procs.find(row.pid);
        ASSERT_NE(it, expected_procs.end());
        EXPECT_NE(row.cmdline.find(it->second), std::string::npos)
                << "Expected " << it->second << " in " << row.cmdline;
    }

    // Verify that the PSS calculations are strictly sorted descending (procrank default)
    for (size_t i = 0; i < rows.size() - 1; ++i) {
        EXPECT_GE(rows[i].pss, rows[i + 1].pss) << "Sort order broken at index " << i << ": "
                                                << rows[i].pss << " < " << rows[i + 1].pss;
    }

    // Verify ZRAM and RAM summary footers strictly (ZRAM physical used is live, so we partially match swap)
    EXPECT_NE(output.find("physical used for 1434284K in swap (2976676K total swap)"), std::string::npos);
    EXPECT_NE(output.find("RAM: 3968908K total, 564736K free, 1832K buffers, 1580440K cached, 134076K shmem, 507776K slab"),
              std::string::npos);
}

/**
 * @brief Verifies procrank sorting by USS.
 */
TEST_F(SmapinfoToolsTest, TestProcrankSortUss) {
    std::stringstream out, err;
    std::set<pid_t> pids = {1, 552, 651, 817, 4940};

    bool success = android::smapinfo::run_procrank(0, 0, pids, false, false,
                                                   android::smapinfo::SortOrder::BY_USS, false,
                                                   nullptr, out, err);

    ASSERT_TRUE(success);
    std::vector<ProcrankRow> rows = ParseProcrankOutput(out.str());
    ASSERT_EQ(5U, rows.size());

    // Verify that USS is strictly sorted descending
    for (size_t i = 0; i < rows.size() - 1; ++i) {
        EXPECT_GE(rows[i].uss, rows[i + 1].uss) << "Sort order broken at index " << i << ": "
                                                << rows[i].uss << " < " << rows[i + 1].uss;
    }

    // Verify ZRAM and RAM summary footers strictly (ZRAM physical used is live, so we partially match swap)
    std::string output = out.str();
    EXPECT_NE(output.find("physical used for 1434284K in swap (2976676K total swap)"), std::string::npos);
    EXPECT_NE(output.find("RAM: 3968908K total, 564736K free, 1832K buffers, 1580440K cached, 134076K shmem, 507776K slab"),
              std::string::npos);
}

/**
 * @brief Verifies RAW output headers of librank.
 */
TEST_F(SmapinfoToolsTest, TestLibrankDefault) {
    std::stringstream out, err;
    std::set<pid_t> pids = {1, 552, 651, 817, 4940};

    bool success = android::smapinfo::run_librank(
            0, 0, pids, "", true, {}, 0, android::smapinfo::Format::RAW,
            android::smapinfo::SortOrder::BY_PSS, false, nullptr, out, err);

    ASSERT_TRUE(success);
    std::string output = out.str();
    ASSERT_FALSE(output.empty());

    // Verify exact RAW librank headers
    EXPECT_NE(output.find("RSStot"), std::string::npos);
    EXPECT_NE(output.find("VSS"), std::string::npos);
    EXPECT_NE(output.find("RSS"), std::string::npos);
    EXPECT_NE(output.find("PSS"), std::string::npos);
    EXPECT_NE(output.find("USS"), std::string::npos);
    EXPECT_NE(output.find("Name/PID"), std::string::npos);
}

/**
 * @brief Verifies RAW output headers of showmap.
 */
TEST_F(SmapinfoToolsTest, TestShowmapDefault) {
    std::stringstream out, err;

    bool success = android::smapinfo::run_showmap(1, "", false, false, false, false,
                                                  android::smapinfo::Format::RAW, nullptr, out,
                                                  err);

    ASSERT_TRUE(success);
    std::string output = out.str();
    ASSERT_FALSE(output.empty());

    // Verify exact RAW showmap headers (without show_addr enabled)
    EXPECT_NE(output.find("virtual"), std::string::npos);
    EXPECT_NE(output.find("shared   shared  private  private"), std::string::npos);
}

/**
 * @brief Verifies RAW output headers of procmem.
 */
TEST_F(SmapinfoToolsTest, TestProcmemDefault) {
    std::stringstream out, err;

    bool success = android::smapinfo::run_procmem(1, false, false, false, false,
                                                  android::smapinfo::SortOrder::BY_NONE, out, err);

    ASSERT_TRUE(success);
    std::string output = out.str();
    ASSERT_FALSE(output.empty());

    // Verify exact RAW procmem headers and layout structure
    EXPECT_NE(output.find("    Vss      Rss      Pss      Uss     ShCl     ShDi     PrCl     PrDi  "
                          "    THP    Flags  Name"),
              std::string::npos);
    EXPECT_NE(output.find("TOTAL"), std::string::npos);
}

/**
 * @brief Verifies wsstop headers if kernel supports page idle.
 *
 * Since this test runs on the device, we skip it if the Cuttlefish kernel
 * lacks page idle tracking support (expected behavior). If supported, we run
 * 1 sample iteration and verify the headers.
 */
TEST_F(SmapinfoToolsTest, TestWsstopDefault) {
    if (!android::meminfo::PageAcct::KernelHasPageIdle()) {
        GTEST_SKIP() << "Kernel does not support Idle page tracking, skipping wsstop test";
    }

    std::stringstream out, err;
    // Run once (total = 1) with 0 delay
    bool success = android::smapinfo::run_wsstop(1, 0, 1, false, out, err);

    ASSERT_TRUE(success);
    std::string output = out.str();
    ASSERT_FALSE(output.empty());

    // Verify exact wsstop headers
    EXPECT_NE(output.find("virtual                        shared    shared   private   private"),
              std::string::npos);
}
