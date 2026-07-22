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

#pragma once

namespace android {
namespace meminfo {

/*
 * Returns kernel page size from /proc/self/smaps.
 * This is required for x86_64 guests that emulate a 16KB page size
 * to userspace, but the underlying kernel still operates on 4KB pages.
 *
 * Returns -1 on failure.
 */
int kernel_page_size();

}  // namespace meminfo
}  // namespace android
