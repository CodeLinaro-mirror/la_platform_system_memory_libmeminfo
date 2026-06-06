// Copyright (C) 2026 The Android Open-Source Project
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

//! Cmdline wrapper around cachestat syscall. See `man 2 cachestat`.

use cachestat_bindgen::__NR_cachestat;
use cachestat_bindgen::cachestat;
use cachestat_bindgen::cachestat_range;
use std::os::fd::AsRawFd;

fn main() {
    if std::env::args().len() != 2 {
        eprintln!("Usage: {} <filename>", std::env::args().next().unwrap());
        std::process::exit(1);
    }
    let filename = std::env::args().nth(1).unwrap();
    let file = std::fs::File::open(filename).unwrap_or_else(|e| {
        eprintln!("Unable to open file: {e:#}");
        std::process::exit(1);
    });

    let cs_range = cachestat_range {
        off: 0,
        len: 0, // 0 => whole file.
    };
    let mut cs = cachestat {
        nr_cache: 0,
        nr_dirty: 0,
        nr_writeback: 0,
        nr_evicted: 0,
        nr_recently_evicted: 0,
    };
    // SAFETY: We provide arguments of the correct type for the syscall. The syscall only modifies
    // the memory pointed to by the 4th argument, which we have an exclusive ref to.
    let r = unsafe { libc::syscall(__NR_cachestat as _, file.as_raw_fd(), &cs_range, &mut cs, 0) };
    if r != 0 {
        eprintln!("cachestat failed: {:#}", std::io::Error::last_os_error());
        std::process::exit(1);
    }

    println!("nr_cache: {}", cs.nr_cache);
    println!("nr_dirty: {}", cs.nr_dirty);
    println!("nr_writeback: {}", cs.nr_writeback);
    println!("nr_evicted: {}", cs.nr_evicted);
    println!("nr_recently_evicted: {}", cs.nr_recently_evicted);
}
