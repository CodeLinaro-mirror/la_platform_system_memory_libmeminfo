/* Copyright (C) 2026 The Android Open Source Project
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

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <fcntl.h>
#include <sched.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <linux/dma-buf.h>
#include <linux/dma-heap.h>

#include <android-base/logging.h>

#include <gtest/gtest.h>

namespace {

static constexpr std::size_t RSS_ERROR = std::numeric_limits<std::size_t>::max();

std::size_t readRss(const std::string &path = "/proc/self/dmabuf_rss") {
    std::size_t rss = RSS_ERROR;
    std::ifstream in(path);

    in >> rss;
    return rss;
}

std::size_t readRss(pid_t tid) {
    return readRss("/proc/" + std::to_string(tid) + "/dmabuf_rss");
}

int dmabuf_heap_alloc(int heap_fd, size_t bytes, unsigned int fd_flags) {
    struct dma_heap_allocation_data data = {
           .len = bytes,
           .fd = 0,
           .fd_flags = fd_flags,
           .heap_flags = 0,
    };

    int ret = ioctl(heap_fd, DMA_HEAP_IOCTL_ALLOC, &data);
    if (ret < 0)
        return ret;
    return data.fd;
}

int allocateDmabuf(std::size_t bytes, unsigned int fd_flags = O_RDWR | O_CLOEXEC) {
    int heap_fd{TEMP_FAILURE_RETRY(open("/dev/dma_heap/system", O_RDONLY))};
    if(heap_fd == -1) {
        std::perror("Heap open failed");
        return heap_fd;
    }

    int dmabuf_fd = dmabuf_heap_alloc(heap_fd, bytes, fd_flags);
    close(heap_fd);

    return dmabuf_fd;
}

} // anonymous namespace

// A global testing::Environment to skip all tests would be nicer, but Android's test runner isn't
// set up to handle it correctly.
class ProcfsDmabufRssApiChecker : public testing::Test {
private:
    const std::string RSS_PATH = "/proc/self/dmabuf_rss";
public:
    void SetUp() override {
        if (!std::filesystem::exists(RSS_PATH)) {
            GTEST_SKIP() << "Kernel does not have dmabuf procfs RSS API: " << RSS_PATH
                         << " does not exist.";
        } else if (std::size_t rss = readRss(); rss) {
            GTEST_SKIP() << "Test does not support running under a parent with any dmabufs or who "
                         << "is on a shared MM / FD list (which this task inherits): " << rss;
        }
    }
};


TEST_F(ProcfsDmabufRssApiChecker,
       threadAllocatesAndMapsAndClosesThenParentAndThreadAccountIdentically) {
    std::thread t([&_func_ = __func__]{
        std::cout << "Starting " << _func_ << " TID: " << gettid() << " PID: " << getpid()
                  << std::endl;

        ASSERT_EQ(readRss(), readRss(gettid()));

        int dmabuf = allocateDmabuf(getpagesize());
        ASSERT_GE(dmabuf, 0);

        ASSERT_EQ(readRss(), readRss(gettid()));
        ASSERT_EQ(readRss(), getpagesize());

        void* vm = mmap(nullptr, getpagesize(), PROT_READ | PROT_WRITE, MAP_SHARED, dmabuf, 0);
        ASSERT_NE(vm, MAP_FAILED);

        ASSERT_EQ(readRss(), readRss(gettid()));
        ASSERT_EQ(readRss(), getpagesize());

        ASSERT_EQ(close(dmabuf), 0);
        ASSERT_EQ(readRss(), readRss(gettid()));
        ASSERT_EQ(readRss(), getpagesize());

        ASSERT_EQ(munmap(vm, getpagesize()), 0);
        ASSERT_EQ(readRss(), 0);
        ASSERT_EQ(readRss(gettid()), 0);
    });

    if (t.joinable()) t.join();
}

TEST_F(ProcfsDmabufRssApiChecker,
       forkAllocatesAndMapsAndClosesThenParentAndChildAccountSeparately) {
    std::cout << "Starting " << __func__ << " PID: " << getpid() << std::endl;
    pid_t pid = fork();
    ASSERT_GE(pid, 0);

    if (pid) {
        int status;
        ASSERT_EQ(waitpid(pid, &status, 0), pid);
        ASSERT_NE(WIFEXITED(status), 0);
        ASSERT_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
    } else {
        std::cout << "Starting " << __func__ << " PID: " << getpid() << " from PPID: " << getppid()
                  << std::endl;

        int dmabuf = allocateDmabuf(getpagesize());
        ASSERT_GE(dmabuf, 0);

        // This buffer should only show up for this child.
        ASSERT_EQ(readRss(), getpagesize());
        ASSERT_EQ(readRss(getppid()), 0);

        void* vm = mmap(nullptr, getpagesize(), PROT_READ | PROT_WRITE, MAP_SHARED, dmabuf, 0);
        ASSERT_NE(vm, MAP_FAILED);

        ASSERT_EQ(readRss(), getpagesize());
        ASSERT_EQ(readRss(getppid()), 0);

        ASSERT_EQ(close(dmabuf), 0);
        ASSERT_EQ(readRss(), getpagesize());
        ASSERT_EQ(readRss(getppid()), 0);

        ASSERT_EQ(munmap(vm, getpagesize()), 0);
        ASSERT_EQ(readRss(), 0);
        ASSERT_EQ(readRss(getppid()), 0);

        ::_exit(EXIT_SUCCESS);
    }
}

TEST_F(ProcfsDmabufRssApiChecker, preForkAllocationIsDuplicated) {
    std::cout << "Starting " << __func__ << " PID: " << getpid() << std::endl;

    int dmabuf = allocateDmabuf(getpagesize());
    ASSERT_GE(dmabuf, 0);
    ASSERT_EQ(readRss(), getpagesize());

    pid_t pid = fork();
    ASSERT_GE(pid, 0);

    if (pid) {
       int status;
       ASSERT_EQ(waitpid(pid, &status, 0), pid);
       ASSERT_NE(WIFEXITED(status), 0);
       ASSERT_EQ(WEXITSTATUS(status), EXIT_SUCCESS);

       ASSERT_EQ(readRss(), getpagesize());
       ASSERT_EQ(close(dmabuf), 0);
       ASSERT_EQ(readRss(), 0);
    } else {
       std::cout << "Starting " << __func__ << " PID: " << getpid() << " from PPID: " << getppid()
                 << std::endl;

       ASSERT_EQ(readRss(), getpagesize());
       ASSERT_EQ(close(dmabuf), 0);
       ASSERT_EQ(readRss(), 0);

       ::_exit(EXIT_SUCCESS);
    }
}

TEST_F(ProcfsDmabufRssApiChecker, MADV_DONTFORK) {
    std::cout << "Starting " << __func__ << " PID: " << getpid() << std::endl;

    int dmabuf = allocateDmabuf(getpagesize());
    ASSERT_GE(dmabuf, 0);
    ASSERT_EQ(readRss(), getpagesize());

    void* vm = mmap(nullptr, getpagesize(), PROT_READ | PROT_WRITE, MAP_SHARED, dmabuf, 0);
    ASSERT_NE(vm, MAP_FAILED);
    ASSERT_EQ(close(dmabuf), 0);

    ASSERT_EQ(readRss(), getpagesize());

    ASSERT_EQ(madvise(vm, getpagesize(), MADV_DONTFORK), 0);

    ASSERT_EQ(readRss(), getpagesize());

    pid_t pid = fork();
    ASSERT_GE(pid, 0);

    if (pid) {
       int status;
       ASSERT_EQ(waitpid(pid, &status, 0), pid);
       ASSERT_NE(WIFEXITED(status), 0);
       ASSERT_EQ(WEXITSTATUS(status), EXIT_SUCCESS);

       ASSERT_EQ(readRss(), getpagesize());
       ASSERT_EQ(munmap(vm, getpagesize()), 0);
       ASSERT_EQ(readRss(), 0);
    } else {
       std::cout << "Starting " << __func__ << " PID: " << getpid() << " from PPID: " << getppid()
                 << std::endl;

       ASSERT_EQ(readRss(), 0);

       ::_exit(EXIT_SUCCESS);
    }
}

// GoogleTest assertions don't work in cloned children.
// We use the exit code to indicate success / failure.
// Because no cleanup is performed, subsequent tests may be skipped if a dmabuf is still allocated
// when an assertion fails.
#define ASSERT_OP_RETURN(a, op, b)                                             \
    do {                                                                       \
        auto v1 = (a);                                                         \
        auto v2 = (b);                                                         \
        if (!(v1 op v2)) {                                                     \
            std::cerr << __FILE__ << ":" << __LINE__ << " Assertion failed:\n" \
                      << #a << " " << #op << " " << #b << "\n"                 \
                      << "Actual: " << v1 << " vs " << v2 << std::endl;        \
            return EXIT_FAILURE;                                               \
        }                                                                      \
    } while (0)

#define ASSERT_EQ_RETURN(a, b) ASSERT_OP_RETURN(a, ==, b)
#define ASSERT_NE_RETURN(a, b) ASSERT_OP_RETURN(a, !=, b)
#define ASSERT_GE_RETURN(a, b) ASSERT_OP_RETURN(a, >=, b)

static int filesChild(void *) {
    std::cout << "Starting " << __func__ << " TID: " << gettid() << " PID: " << getpid()
              << " from PPID: " << getppid() << std::endl;

    // Partial sharing is not supported
    ASSERT_EQ_RETURN(readRss(gettid()), RSS_ERROR);

    int dmabuf = allocateDmabuf(getpagesize());
    ASSERT_GE_RETURN(dmabuf, 0);

    // This task doesn't support accounting, but the parent still does through the shared files
    // struct
    ASSERT_EQ_RETURN(readRss(getppid()), getpagesize());

    int dmabuf2 = allocateDmabuf(getpagesize());
    ASSERT_GE_RETURN(dmabuf2, 0);

    ASSERT_EQ_RETURN(readRss(getppid()), 2 * getpagesize());

    void* vm = mmap(nullptr, getpagesize(), PROT_READ | PROT_WRITE, MAP_SHARED, dmabuf2, 0);
    ASSERT_NE_RETURN(vm, MAP_FAILED);
    ASSERT_EQ_RETURN(close(dmabuf2), 0);
    ASSERT_EQ_RETURN(readRss(getppid()), getpagesize());

    ASSERT_EQ_RETURN(close(dmabuf), 0);
    ASSERT_EQ_RETURN(readRss(getppid()), 0);

    ASSERT_EQ_RETURN(munmap(vm, getpagesize()), 0);

    return EXIT_SUCCESS;
}

TEST_F(ProcfsDmabufRssApiChecker, cloneFilesFDAccountingThenMMAccountingSeparate) {
    std::vector<std::byte> stack(1 << 20);

    int tid = clone(filesChild, &stack.back(), CLONE_FILES | SIGCHLD, NULL);
    ASSERT_NE(tid, -1);

    int status;
    ASSERT_EQ(waitpid(tid, &status, 0), tid);
    ASSERT_TRUE(WIFEXITED(status));
    ASSERT_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
}

pid_t child_tid;  // Bionic's gettid() caching is broken when CLONE_VM is provided with clone

static int vmChild(void *) {
    std::cout << "Starting " << __func__ << " TID: " << child_tid << " PID: " << getpid()
              << " from PPID: " << getppid() << std::endl;

    // Partial sharing is not supported
    ASSERT_EQ_RETURN(readRss(child_tid), RSS_ERROR);

    int dmabuf = allocateDmabuf(getpagesize());
    ASSERT_GE_RETURN(dmabuf, 0);

    // This buffer should not show up for the parent since we didn't use CLONE_FILES.
    ASSERT_EQ_RETURN(readRss(getppid()), 0);

    void* vm = mmap(nullptr, getpagesize(), PROT_READ | PROT_WRITE, MAP_SHARED, dmabuf, 0);
    ASSERT_NE_RETURN(vm, MAP_FAILED);

    // This task doesn't support accounting, but the parent still does through the shared MM
    ASSERT_EQ_RETURN(readRss(getppid()), getpagesize());

    ASSERT_EQ_RETURN(munmap(vm, getpagesize()), 0);
    ASSERT_EQ_RETURN(close(dmabuf), 0);

    ASSERT_EQ_RETURN(readRss(getppid()), 0);

    return EXIT_SUCCESS;
}

TEST_F(ProcfsDmabufRssApiChecker, cloneVmThenNoPartialSharingAccounting) {
    std::vector<std::byte> stack(1 << 20);

    int tid = clone(vmChild, &stack.back(), CLONE_VM | CLONE_CHILD_SETTID | SIGCHLD, NULL, NULL,
                    NULL, &child_tid);
    ASSERT_NE(tid, -1);

    int status;
    ASSERT_EQ(waitpid(tid, &status, 0), tid);
    ASSERT_TRUE(WIFEXITED(status));
    ASSERT_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
}

static int runUnshareFilesTest(int dmabuf, pid_t self, pid_t other) {
    std::cout << "self: " << self << " other: " << other << std::endl;
    // dmabuf should show up for both since CLONE_FILES is/was used.
    ASSERT_EQ_RETURN(readRss(self), readRss(other));
    ASSERT_EQ_RETURN(readRss(self), getpagesize());

    int dmabuf2 = allocateDmabuf(getpagesize());
    ASSERT_GE_RETURN(dmabuf2, 0);

    ASSERT_EQ_RETURN(readRss(self), readRss(other));
    ASSERT_EQ_RETURN(readRss(self), 2 * getpagesize());

    void* vm = mmap(nullptr, getpagesize(), PROT_READ | PROT_WRITE, MAP_SHARED, dmabuf2, 0);
    ASSERT_NE_RETURN(vm, MAP_FAILED);

    ASSERT_EQ_RETURN(readRss(self), readRss(other));
    ASSERT_EQ_RETURN(readRss(self), 2 * getpagesize());

    // The mapping still has a reference to dmabuf2
    ASSERT_EQ_RETURN(close(dmabuf2), 0);
    ASSERT_EQ_RETURN(readRss(self), readRss(other));
    ASSERT_EQ_RETURN(readRss(self), 2 * getpagesize());

    ASSERT_EQ_RETURN(unshare(CLONE_FILES), 0);

    // Other task's accounting should still exist
    ASSERT_EQ_RETURN(readRss(other), 2 * getpagesize());

    // This task's accounting should not (because of partial sharing)
    ASSERT_EQ_RETURN(readRss(self), RSS_ERROR);

    // The other task should still have a reference to both buffers
    ASSERT_EQ_RETURN(close(dmabuf), 0);
    ASSERT_EQ_RETURN(readRss(other), 2 * getpagesize());

    // We still share a MM, so this closes for both
    ASSERT_EQ_RETURN(munmap(vm, getpagesize()), 0);
    ASSERT_EQ_RETURN(readRss(other), getpagesize());

    return EXIT_SUCCESS;
}

TEST_F(ProcfsDmabufRssApiChecker, threadUnshareFilesThenNoPartialSharingAccounting) {
    int dmabuf = allocateDmabuf(getpagesize());
    ASSERT_GE(dmabuf, 0);

    std::thread t([&_func_ = __func__, dmabuf]{
        std::cout << "Starting " << _func_ << " TID: " << gettid() << " PID: " << getpid()
                  << std::endl;
        ASSERT_EQ(runUnshareFilesTest(dmabuf, gettid(), getpid()), EXIT_SUCCESS);
    });

    if (t.joinable()) t.join();

    ASSERT_EQ(close(dmabuf), 0);
    ASSERT_EQ(readRss(), 0);
}

static int unshareFilesChild(void *data) {
    std::cout << "Starting " << __func__ << " TID: " << child_tid << " PID: " << getpid()
              << " from PPID: " << getppid() << std::endl;

    // Just kidding, it's not a pointer
    uintptr_t dmabuf = reinterpret_cast<uintptr_t>(data);

    return runUnshareFilesTest(static_cast<int>(dmabuf), child_tid, getppid());
}

TEST_F(ProcfsDmabufRssApiChecker, cloneUnshareFilesThenNoPartialSharingAccounting) {
    std::vector<std::byte> stack(1 << 20);

    int dmabuf = allocateDmabuf(getpagesize());
    ASSERT_GE(dmabuf, 0);

    int tid = clone(unshareFilesChild, &stack.back(),
                    CLONE_VM | CLONE_FILES | CLONE_CHILD_SETTID | SIGCHLD,
                    reinterpret_cast<void*>(dmabuf), NULL, NULL, &child_tid);
    ASSERT_NE(tid, -1);

    int status;
    ASSERT_EQ(waitpid(tid, &status, 0), tid);
    ASSERT_TRUE(WIFEXITED(status));
    ASSERT_EQ(WEXITSTATUS(status), EXIT_SUCCESS);

    ASSERT_EQ(close(dmabuf), 0);
    ASSERT_EQ(readRss(), 0);
}

TEST(unshare, threadUnshareVMNotPossible) {
    std::thread t([&_func_ = __func__]{
        std::cout << "Starting " << _func_ << " TID: " << gettid() << " PID: " << getpid()
                  << std::endl;

        ASSERT_EQ(unshare(CLONE_VM), -1);
        ASSERT_EQ(errno, EINVAL);
    });

    if (t.joinable()) t.join();
}

static int unshareVMChild(void *) {
    std::cout << "Starting " << __func__ << " PID: " << getpid() << " from PPID: " << getppid()
              << std::endl;

    if (unshare(CLONE_VM) != -1) {
        std::cerr << "unshare succeeded!" << std::endl;
        return EXIT_FAILURE;
    }

    if (errno != EINVAL) {
        std::perror("errno != EINVAL");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

TEST(unshare, unshareVMNotPossible) {
    std::vector<std::byte> stack(1 << 20);

    int tid = clone(unshareVMChild, &stack.back(), CLONE_VM | CLONE_FILES | SIGCHLD, NULL);
    ASSERT_NE(tid, -1);

    int status;
    ASSERT_EQ(waitpid(tid, &status, 0), tid);
    ASSERT_TRUE(WIFEXITED(status));
    ASSERT_EQ(WEXITSTATUS(status), EXIT_SUCCESS);
}

TEST_F(ProcfsDmabufRssApiChecker, dmabufAccountingSurvivesNo_O_CLOEXEC) {
    int sync_pipe[2];
    ASSERT_EQ(pipe2(sync_pipe, O_CLOEXEC), 0);

    int dmabuf = allocateDmabuf(getpagesize(), O_RDWR); // No O_CLOEXEC
    ASSERT_GE(dmabuf, 0);

    pid_t pid = fork();
    ASSERT_GE(pid, 0);

    if (pid) {
        ASSERT_EQ(close(sync_pipe[1]), 0);
        ASSERT_EQ(close(dmabuf), 0);

        // Wait for child to execve. The pipe FD is O_CLOEXEC.
        char buf;
        ASSERT_EQ(read(sync_pipe[0], &buf, 1), 0);
        ASSERT_EQ(close(sync_pipe[0]), 0);

        ASSERT_EQ(readRss(pid), getpagesize());

        // Kill the child since it's just sleeping
        ASSERT_EQ(kill(pid, SIGKILL), 0);

        int status;
        ASSERT_EQ(waitpid(pid, &status, 0), pid);
    } else {
        close(sync_pipe[0]);

        // Look away kids
        char* argv[] = {const_cast<char*>("sleep"), const_cast<char*>("10"), nullptr};

        execvp("sleep", argv);

        // Should only reach here if execvp fails because we should be killed before sleep exits
        std::perror("execvp failed");
        ::_exit(EXIT_FAILURE);
    }
}

static int send_fd(int sock, int fd) {
    struct msghdr msg = {0};
    char buf[CMSG_SPACE(sizeof(int))];
    memset(buf, 0, sizeof(buf));

    struct iovec io = {.iov_base = (void*)"", .iov_len = 1};
    msg.msg_iov = &io;
    msg.msg_iovlen = 1;
    msg.msg_control = buf;
    msg.msg_controllen = sizeof(buf);

    struct cmsghdr* cmsg = CMSG_FIRSTHDR(&msg);
    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS;
    cmsg->cmsg_len = CMSG_LEN(sizeof(int));
    *((int*)CMSG_DATA(cmsg)) = fd;

    return sendmsg(sock, &msg, 0);
}

static int receive_fd(int sock) {
    struct msghdr msg = {0};
    char buf[CMSG_SPACE(sizeof(int))];
    memset(buf, 0, sizeof(buf));

    struct iovec io = {.iov_base = buf, .iov_len = 1};
    msg.msg_iov = &io;
    msg.msg_iovlen = 1;
    msg.msg_control = buf;
    msg.msg_controllen = sizeof(buf);

    if (recvmsg(sock, &msg, 0) < 0) return -1;

    struct cmsghdr* cmsg = CMSG_FIRSTHDR(&msg);
    if (cmsg == NULL || cmsg->cmsg_type != SCM_RIGHTS) return -1;

    return *((int*)CMSG_DATA(cmsg));
}

TEST_F(ProcfsDmabufRssApiChecker, sendDmabufOverUnixSocket) {
    int sv[2];
    ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, sv), 0);

    pid_t pid = fork();
    ASSERT_GE(pid, 0);

    if (pid) {
        ASSERT_EQ(close(sv[1]), 0);

        int dmabuf = allocateDmabuf(getpagesize());
        ASSERT_GE(dmabuf, 0);
        ASSERT_EQ(readRss(), getpagesize());

        ASSERT_GT(send_fd(sv[0], dmabuf), 0);

        // Wait for child to receive and verify
        char c;
        ASSERT_EQ(read(sv[0], &c, 1), 1);

        // Both parent and child should have it now
        ASSERT_EQ(readRss(), getpagesize());
        ASSERT_EQ(readRss(pid), getpagesize());

        ASSERT_EQ(close(dmabuf), 0);
        ASSERT_EQ(readRss(), 0);
        ASSERT_EQ(readRss(pid), getpagesize());

        // Signal child that we closed our FD
        ASSERT_EQ(write(sv[0], "1", 1), 1);

        int status;
        ASSERT_EQ(waitpid(pid, &status, 0), pid);
        ASSERT_TRUE(WIFEXITED(status));
        ASSERT_EQ(WEXITSTATUS(status), EXIT_SUCCESS);

        close(sv[0]);
    } else {
        close(sv[0]);

        int fd = receive_fd(sv[1]);
        ASSERT_GE(fd, 0);

        ASSERT_EQ(readRss(), getpagesize());

        // Signal parent we received it
        ASSERT_EQ(write(sv[1], "1", 1), 1);

        // Wait for parent to close its FD
        char c;
        ASSERT_EQ(read(sv[1], &c, 1), 1);

        // Parent closed its FD, but we still have ours
        ASSERT_EQ(readRss(), getpagesize());

        ASSERT_EQ(close(fd), 0);
        ASSERT_EQ(readRss(), 0);

        close(sv[1]);
        ::_exit(EXIT_SUCCESS);
    }
}
