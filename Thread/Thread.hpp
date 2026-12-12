#pragma once

/**
 * @file Thread.hpp
 * @brief 线程同步、通道 @c Channel 、协程生成器等（命名空间 @c CuThread ）。
 *
 * @par 相关宏
 * - @c CU_THREAD_HAS_GENERATOR ：在具备 @c __cpp_lib_coroutine 时自动定义。
 */

#include <condition_variable>
#include <mutex>
#include <list>
#include <optional>
#include <atomic>
#include <version>

#if defined(__cpp_lib_coroutine) && __cpp_lib_coroutine >= 201902L
#include <concepts>
#include <coroutine>
#define CU_THREAD_HAS_GENERATOR 1
#endif

namespace CuThread
{
    constexpr int Version[]{1, 0, 0, 0};

    template <typename Func>
    struct Synchronize
    {
        std::mutex Mtx{};
        Func F;

        explicit Synchronize(Func func) : F(std::move(func)) {}

        template <typename... Args>
        decltype(auto) operator()(Args &&...args)
        {
            std::lock_guard lock(Mtx);
            return F(std::forward<Args>(args)...);
        }
    };

    constexpr size_t Dynamics = ~size_t{0};

    template <typename T, size_t Limit = 0>
    class Channel
    {
    public:
        std::size_t DynLimit = 0;

        void Write(T &&data)
        {
            std::unique_lock lock(mtx_);
            if constexpr (Limit != 0)
                writeCond_.wait(lock, [&]()
                               {
                if constexpr (Limit == Dynamics)
                {
                    return buffer_.size() < DynLimit;
                }
                else
                {
                    return buffer_.size() < Limit;
                } });
            buffer_.push_back(std::move(data));
            lock.unlock();
            readCond_.notify_all();
        }

        template <typename... Args>
        void Emplace(Args &&...args)
        {
            T val{std::forward<Args>(args)...};
            Write(std::move(val));
        }

        T Read()
        {
            std::unique_lock lock(mtx_);
            readCond_.wait(lock, [&]()
                          { return !buffer_.empty(); });
            auto item = std::move(buffer_.front());
            buffer_.pop_front();
            lock.unlock();
            if constexpr (Limit != 0)
                writeCond_.notify_all();
            return std::move(item);
        }

        [[nodiscard]] auto Length() const
        {
            return buffer_.size();
        }

        [[nodiscard]] auto Empty() const
        {
            return buffer_.empty();
        }

    private:
        std::list<T> buffer_{};
        std::mutex mtx_{};
        std::condition_variable readCond_{};
        std::condition_variable writeCond_{};
    };

    class Semaphore
    {
    public:
	    explicit Semaphore(const size_t count) : count_(count) {}

        void Release(const size_t n = 1)
        {
            if (n == 0)
                return;
            std::unique_lock lock(mtx_);
            count_ += n;
            lock.unlock();
            if (n == 1)
                cv_.notify_one();
            else
                cv_.notify_all();
        }

        void WaitOne()
        {
            std::unique_lock lock(mtx_);
            cv_.wait(lock, [&]() { return count_ != 0; });
            count_--;
        }

        [[nodiscard]] bool TryWaitOne()
        {
            std::unique_lock lock(mtx_);
            if (count_ == 0)
                return false;
            count_--;
            return true;
        }

        [[nodiscard]] size_t Available() const
        {
            std::lock_guard lock(mtx_);
            return count_;
        }

        void lock()
	    {
            WaitOne();
	    }

        void unlock()
	    {
            Release();
	    }

    private:
        mutable std::mutex mtx_;
        std::condition_variable cv_;
        size_t count_;
    };

    template <typename T>
    class Stack
    {
        struct Node
        {
            T Data;
            Node *Next;
        };

        struct TagNode
        {
            int Tag;
            Node *Head;
        };

        std::atomic<TagNode> head_ = TagNode{0, nullptr};

    public:
        void Push(const T &value)
        {
            TagNode next = TagNode{};
            TagNode orig = head_.load(std::memory_order_relaxed);
            Node *node = new Node{};
            node->Data = value;
            do
            {
                node->Next = orig.Head;
                next.Head = node;
                next.Tag = orig.Tag + 1;
            } while (!head_.compare_exchange_weak(orig, next,
                                                 std::memory_order_release,
                                                 std::memory_order_relaxed));
        }

        std::optional<T> Pop()
        {
            TagNode next = TagNode{};
            TagNode orig = head_.load(std::memory_order_relaxed);
            do
            {
                if (orig.Head == nullptr)
                    return std::nullopt;
                next.Head = orig.Head->Next;
                next.Tag = orig.Tag + 1;
            } while (!head_.compare_exchange_weak(orig, next,
                                                 std::memory_order_release,
                                                 std::memory_order_relaxed));
            const auto res = orig.Head->Data;
            delete orig.Head;
            return res;
        }
    };

#ifdef CU_THREAD_HAS_GENERATOR
    template <std::movable T>
    class Generator
    {
    public:
        struct promise_type
        {
            Generator get_return_object()
            {
                return Generator{Handle::from_promise(*this)};
            }
            static std::suspend_always initial_suspend() noexcept
            {
                return {};
            }
            static std::suspend_always final_suspend() noexcept
            {
                return {};
            }

            template <std::convertible_to<T> ValueType>
            std::suspend_always yield_value(ValueType &&value) noexcept
            {
                current_value = std::move(value);
                return {};
            }
            void await_transform() = delete;
            [[noreturn]] static void unhandled_exception() { throw; }
            void return_void()
            {
                current_value.reset();
            }

            std::optional<T> current_value{};
        };

        using Handle = std::coroutine_handle<promise_type>;

        explicit Generator(const Handle handle) : coroutine_{handle}
        {
        }

        Generator() = default;
        ~Generator()
        {
            if (coroutine_)
            {
                coroutine_.destroy();
            }
        }

        Generator(const Generator &) = delete;
        Generator &operator=(const Generator &) = delete;

        Generator(Generator &&other) noexcept : coroutine_{other.coroutine_}
        {
            other.coroutine_ = {};
        }
        Generator &operator=(Generator &&other) noexcept
        {
            if (this != &other)
            {
                if (coroutine_)
                {
                    coroutine_.destroy();
                }
                coroutine_ = other.coroutine_;
                other.coroutine_ = {};
            }
            return *this;
        }

        class Iter
        {
        public:
            using iterator_category = std::input_iterator_tag;
            using value_type = T;
            using difference_type = std::int64_t;
            using pointer = T *;
            using reference = T &;

            Iter &operator++()
            {
                coroutine_.resume();
                return *this;
            }

            const T &operator*() const
            {
                return *coroutine_.promise().current_value;
            }

            bool operator==(std::default_sentinel_t) const
            {
                return !coroutine_ || !coroutine_.promise().current_value.has_value();
            }

            bool operator==(const Iter &it) const
            {
                const bool lv = coroutine_ && coroutine_.promise().current_value.has_value();
                const bool rv = it.coroutine_ && it.coroutine_.promise().current_value.has_value();

                if (lv && rv)
                    return *coroutine_.promise().current_value == *it.coroutine_.promise().current_value;

                // Both exhausted / default-constructed iterators compare equal (range-for end).
                return !lv && !rv;
            }

            bool operator!=(const Iter &it) const
            {
                return !(*this == it);
            }

            Iter() = default;
            explicit Iter(const Handle coroutine) : coroutine_{coroutine} {}

        private:
            Handle coroutine_{};
        };

        Iter begin()
        {
            if (coroutine_)
            {
                coroutine_.resume();
            }
            return Iter{coroutine_};
        }

        Iter end()
        {
            return {};
        }

    private:
        Handle coroutine_;
    };
#endif
}
