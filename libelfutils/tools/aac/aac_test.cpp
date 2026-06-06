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

#include "aac.h"

#include <android-base/file.h>
#include <gtest/gtest.h>

TEST(AppAlignmentCheckerTest, EmptyInput) {
    std::vector<PathInfo> paths;
    AppAlignmentChecker checker(paths);
    EXPECT_TRUE(checker.run());
}

TEST(AppAlignmentCheckerTest, NonExistentInput) {
    std::vector<PathInfo> paths = {{"/path/to/nowhere", "nowhere"}};
    AppAlignmentChecker checker(paths);
    EXPECT_TRUE(checker.run());
}

TEST(AppAlignmentCheckerTest, DummyNonElfNonApk) {
    TemporaryFile tf;
    std::vector<PathInfo> paths = {{tf.path, "dummy"}};
    AppAlignmentChecker checker(paths);
    EXPECT_TRUE(checker.run());
}

TEST(AppAlignmentCheckerTest, InvalidApkFails) {
    TemporaryDir td;
    std::filesystem::path apkPath = std::filesystem::path(td.path) / "invalid.apk";
    android::base::WriteStringToFile("not an apk", apkPath.string());

    std::vector<PathInfo> paths = {{apkPath, "invalid.apk"}};
    AppAlignmentChecker checker(paths);
    EXPECT_FALSE(checker.run());
}

TEST(AppAlignmentCheckerTest, ValidApkPasses) {
    TemporaryDir td;
    std::filesystem::path apkPath = std::filesystem::path(td.path) / "valid.apk";

    // This is a compressed data file containing a file called 'test.txt' which
    // has the data 'hello world'. Furthermore, this file has been 16 KB
    // aligned using Android's zipalign tool.
    const char testZip[] = {
            '\x50', '\x4b', '\x03', '\x04', '\x0a', '\x00', '\x00', '\x00', '\x00', '\x00', '\x9a',
            '\x76', '\x89', '\x5c', '\x2d', '\x3b', '\x08', '\xaf', '\x0c', '\x00', '\x00', '\x00',
            '\x0c', '\x00', '\x00', '\x00', '\x08', '\x00', '\x1e', '\x00', '\x74', '\x65', '\x73',
            '\x74', '\x2e', '\x74', '\x78', '\x74', '\x55', '\x54', '\x09', '\x00', '\x03', '\xb4',
            '\x1f', '\xd8', '\x69', '\xb4', '\x1f', '\xd8', '\x69', '\x75', '\x78', '\x0b', '\x00',
            '\x01', '\x04', '\xfe', '\xae', '\x0a', '\x00', '\x04', '\x53', '\x5f', '\x01', '\x00',
            '\x00', '\x00', '\x68', '\x65', '\x6c', '\x6c', '\x6f', '\x20', '\x77', '\x6f', '\x72',
            '\x6c', '\x64', '\x0a', '\x50', '\x4b', '\x01', '\x02', '\x1e', '\x03', '\x0a', '\x00',
            '\x00', '\x00', '\x00', '\x00', '\x9a', '\x76', '\x89', '\x5c', '\x2d', '\x3b', '\x08',
            '\xaf', '\x0c', '\x00', '\x00', '\x00', '\x0c', '\x00', '\x00', '\x00', '\x08', '\x00',
            '\x18', '\x00', '\x00', '\x00', '\x00', '\x00', '\x01', '\x00', '\x00', '\x00', '\xa0',
            '\x81', '\x00', '\x00', '\x00', '\x00', '\x74', '\x65', '\x73', '\x74', '\x2e', '\x74',
            '\x78', '\x74', '\x55', '\x54', '\x05', '\x00', '\x03', '\xb4', '\x1f', '\xd8', '\x69',
            '\x75', '\x78', '\x0b', '\x00', '\x01', '\x04', '\xfe', '\xae', '\x0a', '\x00', '\x04',
            '\x53', '\x5f', '\x01', '\x00', '\x50', '\x4b', '\x05', '\x06', '\x00', '\x00', '\x00',
            '\x00', '\x01', '\x00', '\x01', '\x00', '\x4e', '\x00', '\x00', '\x00', '\x50', '\x00',
            '\x00', '\x00', '\x00', '\x00'};

    android::base::WriteStringToFile(std::string(testZip, sizeof(testZip)), apkPath.string());

    std::vector<PathInfo> paths = {{apkPath, "valid.apk"}};
    AppAlignmentChecker checker(paths);
    EXPECT_TRUE(checker.run());
}

TEST(AppAlignmentCheckerTest, MultipleApksWithOneInvalidFails) {
    TemporaryDir td;
    std::filesystem::path validApkPath = std::filesystem::path(td.path) / "valid.apk";
    std::filesystem::path invalidApkPath = std::filesystem::path(td.path) / "invalid.apk";

    // An empty but structurally valid zip file.
    const char kEmptyZip[] = {'\x50', '\x4b', '\x05', '\x06', '\x00', '\x00', '\x00', '\x00',
                              '\x00', '\x00', '\x00', '\x00', '\x00', '\x00', '\x00', '\x00',
                              '\x00', '\x00', '\x00', '\x00', '\x00', '\x00'};

    android::base::WriteStringToFile(std::string(kEmptyZip, sizeof(kEmptyZip)),
                                     validApkPath.string());
    android::base::WriteStringToFile("not an apk", invalidApkPath.string());

    // Processing invalid then valid should result in overall failure,
    // ensuring a subsequent success doesn't overwrite a previous failure.
    std::vector<PathInfo> paths = {{invalidApkPath, "invalid.apk"}, {validApkPath, "valid.apk"}};
    AppAlignmentChecker checker(paths);
    EXPECT_FALSE(checker.run());
}
