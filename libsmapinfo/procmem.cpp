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

#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <functional>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <meminfo/procmeminfo.h>
#include <smapinfo.h>

namespace android {
namespace smapinfo {

using Vma = ::android::meminfo::Vma;
using ProcMemInfo = ::android::meminfo::ProcMemInfo;
using MemUsage = ::android::meminfo::MemUsage;

static void print_separator(std::stringstream& ss, bool show_wss) {
    if (show_wss) {
        ss << "-------  -------  -------  -------  -------  -------  -------  -------  -------\n";
        return;
    }
    ss << "-------  -------  -------  -------  -------  -------  -------  -------  -------  "
          "-------\n";
}

static void print_header(std::stringstream& ss, bool show_wss) {
    if (show_wss) {
        ss << std::setw(7) << "WRss" << "  " << std::setw(7) << "WPss" << "  "
           << std::setw(7) << "WUss" << "  " << std::setw(7) << "WShCl" << "  "
           << std::setw(7) << "WShDi" << "  " << std::setw(7) << "WPrCl" << "  "
           << std::setw(7) << "WPrDi" << "  " << std::setw(7) << "THP" << "  "
           << std::setw(7) << "Flags" << "  Name\n";
    } else {
        ss << std::setw(7) << "Vss" << "  " << std::setw(7) << "Rss" << "  "
           << std::setw(7) << "Pss" << "  " << std::setw(7) << "Uss" << "  "
           << std::setw(7) << "ShCl" << "  " << std::setw(7) << "ShDi" << "  "
           << std::setw(7) << "PrCl" << "  " << std::setw(7) << "PrDi" << "  "
           << std::setw(7) << "THP" << "  " << std::setw(7) << "Flags" << "  Name\n";
    }
    print_separator(ss, show_wss);
}

static void print_stats(std::stringstream& ss, const MemUsage& stats, bool show_wss) {
    if (!show_wss) {
        ss << std::setw(6) << stats.vss << "K  ";
    }

    ss << std::setw(6) << stats.rss << "K  "
       << std::setw(6) << stats.pss << "K  "
       << std::setw(6) << stats.uss << "K  "
       << std::setw(6) << stats.shared_clean << "K  "
       << std::setw(6) << stats.shared_dirty << "K  "
       << std::setw(6) << stats.private_clean << "K  "
       << std::setw(6) << stats.private_dirty << "K  "
       << std::setw(6) << stats.thp << "K ";
}

static int show(const MemUsage& proc_stats, const std::vector<Vma>& maps, bool show_wss,
                bool hide_zeroes, std::ostream& out) {
    std::stringstream ss;
    print_header(ss, show_wss);
    for (auto& vma : maps) {
        const MemUsage& vma_stats = vma.usage;
        if (hide_zeroes && vma_stats.rss == 0) {
            continue;
        }
        print_stats(ss, vma_stats, show_wss);

        // TODO: b/141711064 fix libprocinfo to record (p)rivate or (s)hared flag
        // for now always report as private
        std::string flags_str("---p");
        if (vma.flags & PROT_READ) flags_str[0] = 'r';
        if (vma.flags & PROT_WRITE) flags_str[1] = 'w';
        if (vma.flags & PROT_EXEC) flags_str[2] = 'x';

        ss << std::setw(7) << flags_str << "  " << vma.name << "\n";
    }
    print_separator(ss, show_wss);
    print_stats(ss, proc_stats, show_wss);
    ss << "TOTAL" << std::endl;
    out << ss.str();

    return 0;
}

bool run_procmem(pid_t pid, bool show_wss, bool hide_zeroes, bool use_pageidle, bool reset_wss,
                 SortOrder sort_order, std::ostream& out, std::ostream& err) {
    if (reset_wss) {
        if (!ProcMemInfo::ResetWorkingSet(pid)) {
            err << "Failed to reset working set of pid : " << pid << std::endl;
            return false;
        }
        return true;
    }

    auto pss_sort = [](const Vma& a, const Vma& b) {
        uint64_t pss_a = a.usage.pss;
        uint64_t pss_b = b.usage.pss;
        return pss_a > pss_b;
    };

    auto uss_sort = [](const Vma& a, const Vma& b) {
        uint64_t uss_a = a.usage.uss;
        uint64_t uss_b = b.usage.uss;
        return uss_a > uss_b;
    };

    std::function<bool(const Vma& a, const Vma& b)> sort_func = nullptr;
    if (sort_order == SortOrder::BY_PSS) {
        sort_func = pss_sort;
    } else if (sort_order == SortOrder::BY_USS) {
        sort_func = uss_sort;
    } else if (sort_order != SortOrder::BY_NONE) {
        err << "Unsupported sort order for procmem" << std::endl;
        return false;
    }

    ProcMemInfo proc(pid, show_wss);
    std::vector<Vma> maps;
    if (show_wss && use_pageidle) {
        maps = proc.MapsWithPageIdle();
    } else {
        maps = proc.Maps();
    }

    const MemUsage& proc_stats = show_wss ? proc.Wss() : proc.Usage();

    if (sort_func != nullptr) {
        std::sort(maps.begin(), maps.end(), sort_func);
    }

    return show(proc_stats, maps, show_wss, hide_zeroes, out) == 0;
}

}  // namespace smapinfo
}  // namespace android
