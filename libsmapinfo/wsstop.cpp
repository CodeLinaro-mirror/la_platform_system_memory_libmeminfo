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

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include <android-base/stringprintf.h>
#include <meminfo/pageacct.h>
#include <meminfo/procmeminfo.h>
#include <smapinfo.h>
#include "../../meminfo_private.h"

namespace android {
namespace smapinfo {

using ::android::meminfo::ProcMemInfo;
using ::android::meminfo::Vma;

static void print_header(std::ostream& out) {
    const char* addr1 = "           start              end ";
    const char* addr2 = "            addr             addr ";

    out << ::android::base::StringPrintf(
            "%s  virtual                        shared    shared   private   private\n", addr1);
    out << ::android::base::StringPrintf(
            "%s     size       RSS       PSS     clean     dirty     clean     dirty      swap   "
            "swapPSS",
            addr2);
    out << " object\n";
}

static void print_divider(std::ostream& out) {
    out << "---------------- ---------------- ";
    out << "--------- --------- --------- --------- --------- --------- --------- --------- "
           "--------- ";
    out << "------------------------------\n";
}

static void print_vma(const Vma& v, std::ostream& out) {
    out << ::android::base::StringPrintf("%16" PRIx64 " %16" PRIx64 " ", v.start, v.end);
    out << ::android::base::StringPrintf(
            "%8" PRIu64 "K %8" PRIu64 "K %8" PRIu64 "K %8" PRIu64 "K %8" PRIu64 "K %8" PRIu64
            "K %8" PRIu64 "K %8" PRIu64 "K %8" PRIu64 "K ",
            v.usage.vss, v.usage.rss, v.usage.pss, v.usage.shared_clean, v.usage.shared_dirty,
            v.usage.private_clean, v.usage.private_dirty, v.usage.swap, v.usage.swap_pss);
    out << v.name << "\n";
}

static bool same_vma(const Vma& cur, const Vma& last) {
    return (cur.start == last.start && cur.end == last.end && cur.name == last.name &&
            cur.flags == last.flags && cur.offset == last.offset);
}

static Vma diff_vma_params(const Vma& cur, const Vma& last) {
    Vma res;
    res.usage.shared_clean = cur.usage.shared_clean > last.usage.shared_clean
                                     ? cur.usage.shared_clean - last.usage.shared_clean
                                     : 0;
    res.usage.shared_dirty = cur.usage.shared_dirty > last.usage.shared_dirty
                                     ? cur.usage.shared_dirty - last.usage.shared_dirty
                                     : 0;
    res.usage.private_clean = cur.usage.private_clean > last.usage.private_clean
                                      ? cur.usage.private_clean - last.usage.private_clean
                                      : 0;
    res.usage.private_dirty = cur.usage.private_dirty > last.usage.private_dirty
                                      ? cur.usage.private_dirty - last.usage.private_dirty
                                      : 0;

    res.usage.rss = cur.usage.rss > last.usage.rss ? cur.usage.rss - last.usage.rss : 0;
    res.usage.pss = cur.usage.pss > last.usage.pss ? cur.usage.pss - last.usage.pss : 0;
    res.usage.uss = cur.usage.uss > last.usage.uss ? cur.usage.uss - last.usage.uss : 0;
    res.usage.swap = cur.usage.swap > last.usage.swap ? cur.usage.swap - last.usage.swap : 0;
    res.usage.swap_pss =
            cur.usage.swap_pss > last.usage.swap_pss ? cur.usage.swap_pss - last.usage.swap_pss : 0;

    // set vma properties to the same as the current one.
    res.start = cur.start;
    res.end = cur.end;
    res.offset = cur.offset;
    res.flags = cur.flags;
    res.name = cur.name;
    return res;
}

static void diff_workingset(std::vector<Vma>& wss, std::vector<Vma>& old, std::vector<Vma>* res) {
    res->clear();
    auto vma_sorter = [](const Vma& a, const Vma& b) { return a.start < b.start; };
    std::sort(wss.begin(), wss.end(), vma_sorter);
    std::sort(old.begin(), old.end(), vma_sorter);
    if (old.empty()) {
        *res = wss;
        return;
    }

    for (auto& i : wss) {
        bool found_same_vma = false;
        for (auto& j : old) {
            if (same_vma(i, j)) {
                res->emplace_back(diff_vma_params(i, j));
                found_same_vma = true;
                break;
            }
        }

        if (!found_same_vma) {
            res->emplace_back(i);
        }
    }

    std::sort(res->begin(), res->end(), vma_sorter);
    return;
}

bool run_wsstop(pid_t pid, int32_t delay, int32_t total, bool only_private, std::ostream& out,
                std::ostream& err) {
    if (!::android::meminfo::PageAcct::KernelHasPageIdle()) {
        err << "Missing support for Idle page tracking in the kernel\n";
        return false;
    }

    std::vector<Vma> last_wss = {};
    std::vector<Vma> diff_wss = {};
    uint32_t nr_refresh = 0;

    while (true) {
        std::unique_ptr<ProcMemInfo> proc_mem = std::make_unique<ProcMemInfo>(pid, true);
        std::vector<Vma> wss = proc_mem->MapsWithPageIdle();

        auto filter_fn = [only_private](const Vma& v) {
            return v.usage.rss == 0 ||
                   (only_private && v.usage.private_clean == 0 && v.usage.private_dirty == 0);
        };

        diff_workingset(wss, last_wss, &diff_wss);
        diff_wss.erase(std::remove_if(diff_wss.begin(), diff_wss.end(), filter_fn), diff_wss.end());
        if ((nr_refresh % 5) == 0) {
            print_header(out);
            print_divider(out);
        }

        for (const auto& v : diff_wss) {
            print_vma(v, out);
        }

        nr_refresh++;
        if (nr_refresh == total) {
            break;
        }

        last_wss = wss;
        if (delay > 0) {
            sleep(delay);
        }
        print_divider(out);
    }

    return true;
}

}  // namespace smapinfo
}  // namespace android
