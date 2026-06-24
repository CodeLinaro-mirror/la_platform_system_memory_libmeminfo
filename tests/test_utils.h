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

#include <unistd.h>
#include <gtest/gtest.h>
#include <android-base/logging.h>

// Macro to gracefully skip tests when lacking root privileges
#define SKIP_IF_NOT_ROOT() \
    if (getuid() != 0) { \
        GTEST_SKIP() << "Must be root to run this test"; \
    }

// Macro to suppress expected libmeminfo log spam during negative tests
#define SUPPRESS_EXPECTED_LOGS() \
    android::base::ScopedLogSeverity sls(android::base::FATAL)
