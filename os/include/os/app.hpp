/**
 * @file include/app.hpp
 * @brief C++23 zero-overhead RAII and lock-free concurrency wrappers over native OS APIs.
 */

#ifndef OS_APP_HPP
#define OS_APP_HPP

#include <cstddef>
#include <cstdint>

extern "C" {
#ifndef _Static_assert
#define _Static_assert static_assert
#define OS_APP_UNDEF_STATIC_ASSERT
#endif
#ifndef _Noreturn
#define _Noreturn [[noreturn]]
#define OS_APP_UNDEF_NORETURN
#endif
#ifndef _Alignof
#define _Alignof alignof
#define OS_APP_UNDEF_ALIGNOF
#endif

#include <kernel/config.h>
#include <os/app.h>
#include <os/io.h>
#include <os/ioctl.h>
#include <os/sync.h>
#include <os/task.h>

#ifdef OS_APP_UNDEF_ALIGNOF
#undef _Alignof
#undef OS_APP_UNDEF_ALIGNOF
#endif
#ifdef OS_APP_UNDEF_NORETURN
#undef _Noreturn
#undef OS_APP_UNDEF_NORETURN
#endif
#ifdef OS_APP_UNDEF_STATIC_ASSERT
#undef _Static_assert
#undef OS_APP_UNDEF_STATIC_ASSERT
#endif
}

namespace os {

consteval bool is_pow2(std::size_t n) noexcept
{
    return n != 0u && (n & (n - 1u)) == 0u;
}

consteval bool valid_stack_size(std::size_t bytes) noexcept
{
    return bytes >= 512u && (bytes % 8u) == 0u;
}

#if ENABLE_SYNC
class Mutex {
public:
    constexpr Mutex() noexcept = default;
    ~Mutex() noexcept          = default;

    Mutex(const Mutex &)            = delete;
    Mutex &operator=(const Mutex &) = delete;
    Mutex(Mutex &&)                 = delete;
    Mutex &operator=(Mutex &&)      = delete;

    int  lock() noexcept { return ::os_mutex_lock(&m_); }
    bool try_lock() noexcept { return ::os_mutex_trylock(&m_) == EOK; }
    int  unlock() noexcept { return ::os_mutex_unlock(&m_); }

    os_mutex_t *native_handle() noexcept { return &m_; }

private:
    os_mutex_t m_ = OS_MUTEX_INITIALIZER;
};

static_assert(sizeof(Mutex) == sizeof(os_mutex_t));
static_assert(!__is_polymorphic(Mutex));

class MutexGuard {
public:
    explicit MutexGuard(Mutex &m) noexcept : m_(m) { (void)m_.lock(); }
    ~MutexGuard() noexcept { (void)m_.unlock(); }

    MutexGuard(const MutexGuard &)            = delete;
    MutexGuard &operator=(const MutexGuard &) = delete;
    MutexGuard(MutexGuard &&)                 = delete;
    MutexGuard &operator=(MutexGuard &&)      = delete;

private:
    Mutex &m_;
};

static_assert(!__is_polymorphic(MutexGuard));

#if ENABLE_CONDVAR
class CondVar {
public:
    constexpr CondVar() noexcept = default;
    ~CondVar() noexcept          = default;

    CondVar(const CondVar &)            = delete;
    CondVar &operator=(const CondVar &) = delete;
    CondVar(CondVar &&)                 = delete;
    CondVar &operator=(CondVar &&)      = delete;

    int wait(Mutex &m) noexcept { return ::os_cond_wait(&c_, m.native_handle()); }
    int wait_timeout_us(Mutex &m, std::uint64_t timeout_us) noexcept
    {
        return ::os_cond_wait_timeout_us(&c_, m.native_handle(), timeout_us);
    }
    int signal() noexcept { return ::os_cond_signal(&c_); }
    int broadcast() noexcept { return ::os_cond_broadcast(&c_); }

    os_cond_t *native_handle() noexcept { return &c_; }

private:
    os_cond_t c_ = OS_COND_INITIALIZER;
};

static_assert(sizeof(CondVar) == sizeof(os_cond_t));
static_assert(!__is_polymorphic(CondVar));
#endif /* ENABLE_CONDVAR */
#endif /* ENABLE_SYNC */

class File {
public:
    constexpr File() noexcept = default;
    explicit constexpr File(int fd) noexcept : fd_(fd) {}
    File(const char *path, int flags) noexcept : fd_(::io_open(path, flags)) {}
    ~File() noexcept { (void)close(); }

    File(const File &)            = delete;
    File &operator=(const File &) = delete;

    File(File &&other) noexcept : fd_(other.fd_) { other.fd_ = -1; }
    File &operator=(File &&other) noexcept
    {
        if (this != &other) {
            (void)close();
            fd_       = other.fd_;
            other.fd_ = -1;
        }
        return *this;
    }

    static File open(const char *path, int flags) noexcept { return File(path, flags); }

    int close() noexcept
    {
        if (fd_ < 0) {
            return 0;
        }
        int rc = ::io_close(fd_);
        fd_    = -1;
        return rc;
    }

    long read(void *buf, std::size_t count) const noexcept
    {
        return ::io_read(fd_, buf, count);
    }

    long write(const void *buf, std::size_t count) const noexcept
    {
        return ::io_write(fd_, buf, count);
    }

    int ioctl(unsigned long request, void *arg = nullptr) const noexcept
    {
        return ::io_ioctl(fd_, request, arg);
    }

    int  fd() const noexcept { return fd_; }
    bool is_open() const noexcept { return fd_ >= 0; }
    explicit operator bool() const noexcept { return fd_ >= 0; }

    int release() noexcept
    {
        int fd = fd_;
        fd_    = -1;
        return fd;
    }

private:
    int fd_ = -1;
};

static_assert(sizeof(File) == sizeof(int));
static_assert(!__is_polymorphic(File));

template <typename T, std::size_t N>
class SpscQueue {
    static_assert(N >= 2u && (N & (N - 1u)) == 0u && N <= 0x80000000u,
                  "SpscQueue capacity N must be a power of two in [2, 2^31]");

public:
    constexpr SpscQueue() noexcept = default;
    ~SpscQueue() noexcept          = default;

    SpscQueue(const SpscQueue &)            = delete;
    SpscQueue &operator=(const SpscQueue &) = delete;
    SpscQueue(SpscQueue &&)                 = delete;
    SpscQueue &operator=(SpscQueue &&)      = delete;

    bool push(const T &item) noexcept
    {
        const std::uint32_t h = __atomic_load_n(&head_, __ATOMIC_RELAXED);
        const std::uint32_t t = __atomic_load_n(&tail_, __ATOMIC_ACQUIRE);
        if ((h - t) >= static_cast<std::uint32_t>(N)) {
            return false;
        }
        buf_[h & mask_] = item;
        __atomic_store_n(&head_, h + 1u, __ATOMIC_RELEASE);
        return true;
    }

    bool pop(T &out) noexcept
    {
        const std::uint32_t t = __atomic_load_n(&tail_, __ATOMIC_RELAXED);
        const std::uint32_t h = __atomic_load_n(&head_, __ATOMIC_ACQUIRE);
        if (h == t) {
            return false;
        }
        out = buf_[t & mask_];
        __atomic_store_n(&tail_, t + 1u, __ATOMIC_RELEASE);
        return true;
    }

    bool empty() const noexcept
    {
        return __atomic_load_n(&head_, __ATOMIC_ACQUIRE) ==
               __atomic_load_n(&tail_, __ATOMIC_ACQUIRE);
    }

    bool full() const noexcept
    {
        const std::uint32_t h = __atomic_load_n(&head_, __ATOMIC_ACQUIRE);
        const std::uint32_t t = __atomic_load_n(&tail_, __ATOMIC_ACQUIRE);
        return (h - t) >= static_cast<std::uint32_t>(N);
    }

    std::size_t size() const noexcept
    {
        const std::uint32_t h = __atomic_load_n(&head_, __ATOMIC_ACQUIRE);
        const std::uint32_t t = __atomic_load_n(&tail_, __ATOMIC_ACQUIRE);
        return static_cast<std::size_t>(h - t);
    }

    static consteval std::size_t capacity() noexcept { return N; }

private:
    static constexpr std::uint32_t mask_ = static_cast<std::uint32_t>(N - 1u);
    std::uint32_t                  head_ = 0u;
    std::uint32_t                  tail_ = 0u;
    T                              buf_[N]{};
};

class EventFlags {
public:
    constexpr EventFlags() noexcept = default;
    explicit constexpr EventFlags(std::uint32_t initial) noexcept : bits_(initial) {}
    ~EventFlags() noexcept = default;

    EventFlags(const EventFlags &)            = delete;
    EventFlags &operator=(const EventFlags &) = delete;
    EventFlags(EventFlags &&)                 = delete;
    EventFlags &operator=(EventFlags &&)      = delete;

    std::uint32_t set(std::uint32_t mask) noexcept
    {
        return __atomic_fetch_or(&bits_, mask, __ATOMIC_RELEASE) | mask;
    }

    std::uint32_t clear(std::uint32_t mask) noexcept
    {
        return __atomic_fetch_and(&bits_, ~mask, __ATOMIC_RELEASE) & ~mask;
    }

    std::uint32_t get() const noexcept
    {
        return __atomic_load_n(&bits_, __ATOMIC_ACQUIRE);
    }

    bool try_take(std::uint32_t mask, bool all = false,
                  std::uint32_t *out_bits = nullptr) noexcept
    {
        std::uint32_t cur = __atomic_load_n(&bits_, __ATOMIC_ACQUIRE);
        for (;;) {
            const std::uint32_t matched = cur & mask;
            const bool          ready   = all ? (mask != 0u && matched == mask) : (matched != 0u);
            if (!ready) {
                return false;
            }
            if (__atomic_compare_exchange_n(&bits_, &cur, cur & ~matched, true,
                                            __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
                if (out_bits) {
                    *out_bits = matched;
                }
                return true;
            }
        }
    }

private:
    std::uint32_t bits_ = 0u;
};

static_assert(sizeof(EventFlags) == sizeof(std::uint32_t));
static_assert(!__is_polymorphic(EventFlags));

} /* namespace os */

#endif /* OS_APP_HPP */
