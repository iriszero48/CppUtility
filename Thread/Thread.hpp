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
/** @def CU_THREAD_HAS_GENERATOR
 *  @brief 已启用协程 @c Generator （需 C++20 @c __cpp_lib_coroutine ）。
 */
#define CU_THREAD_HAS_GENERATOR 1
#endif

/**
 * @namespace CuThread
 * @brief 线程同步原语、有界通道与可选协程生成器。
 */
namespace CuThread
{
    /** @brief 模块版本号 @c {major, minor, patch, build} 。 */
        constexpr int Version[]{1, 0, 0, 0};

    /** @brief 用互斥锁包装可调用对象，保证串行执行。 */
        template <typename Func>
    struct Synchronize
    {
        /** @brief 保护 @c F 的互斥量。 */
        std::mutex Mtx{};
        /** @brief 被串行化的目标可调用对象。 */
        Func F;

        /**
         * @brief 保存可调用对象副本。
         * @param[in] func 目标函数对象
         */
        explicit Synchronize(Func func) : F(std::move(func)) {}

        /**
         * @brief 加锁后转发调用 @c F 。
         * @tparam Args 参数类型
         * @param[in] args 转发给 @c F 的参数
         * @return @c F 的返回值
         */
        template <typename... Args>
        decltype(auto) operator()(Args &&...args)
        {
            std::lock_guard lock(Mtx);
            return F(std::forward<Args>(args)...);
        }
    };

    /** @brief @c Channel 动态容量模板实参标记。 */
        constexpr size_t Dynamics = ~size_t{0};

    /** @brief 有界或无界阻塞队列（多生产者/消费者）。 */
        template <typename T, size_t Limit = 0>
    class Channel
    {
    public:
        /** @brief 当 @c Limit==Dynamics 时的运行时容量上限。 */
                std::size_t DynLimit = 0;

        /**
         * @brief 阻塞写入直至有空间。
         * @param[in] data 待写入元素（移动）
         */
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

        /**
         * @brief 原位构造并写入。
         * @tparam Args 构造 @c T 的参数类型
         * @param[in] args 转发给 @c T 构造函数的参数
         */
        template <typename... Args>
                void Emplace(Args &&...args)
        {
            T val{std::forward<Args>(args)...};
            Write(std::move(val));
        }

        /**
         * @brief 阻塞读取首元素。
         * @return 队首元素（移动出队）
         */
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

        /**
         * @brief 当前队列长度。
         * @return 元素个数
         */
                [[nodiscard]] auto Length() const
        {
            return buffer_.size();
        }

        /**
         * @brief 队列是否为空。
         * @return 无元素时为 @c true
         */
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

    /** @brief 计数信号量，可作轻量锁使用。 */
        class Semaphore
    {
    public:
        /**
         * @brief 以初值 @p count 构造信号量。
         * @param[in] count 初始可用计数
         */
	    explicit Semaphore(const size_t count) : count_(count) {}

        /**
         * @brief 增加计数并唤醒等待者。
         * @param[in] n 增加量（默认 1）
         */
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

        /** @brief 阻塞直至计数大于 0 并减一。 */
                void WaitOne()
        {
            std::unique_lock lock(mtx_);
            cv_.wait(lock, [&]() { return count_ != 0; });
            count_--;
        }

        /**
         * @brief 非阻塞获取；失败返回 @c false 。
         * @return 成功获取为 @c true
         */
                [[nodiscard]] bool TryWaitOne()
        {
            std::unique_lock lock(mtx_);
            if (count_ == 0)
                return false;
            count_--;
            return true;
        }

        /**
         * @brief 当前可用计数。
         * @return 剩余许可数
         */
                [[nodiscard]] size_t Available() const
        {
            std::lock_guard lock(mtx_);
            return count_;
        }

        /** @brief 同 @c WaitOne （BasicLockable ）。 */
                void lock()
	    {
            WaitOne();
	    }

        /** @brief 同 @c Release(1) 。 */
                void unlock()
	    {
            Release();
	    }

    private:
        mutable std::mutex mtx_;
        std::condition_variable cv_;
        size_t count_;
    };

    /** @brief 无锁栈（CAS）；节点由 @c new 分配。 */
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
        /**
         * @brief 压栈。
         * @param[in] value 待压入元素
         */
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

        /**
         * @brief 弹栈；空时返回 @c nullopt 。
         * @return 栈顶元素或空
         */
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
    /** @brief C++20 协程生成器（需 @c CU_THREAD_HAS_GENERATOR ）。 */
        template <std::movable T>
    class Generator
    {
    public:
        /** @brief 协程 promise 类型（产出 @c T 的生成器）。 */
        struct promise_type
        {
            /**
             * @brief 由 promise 构造关联的 @c Generator 。
             * @return 生成器句柄包装
             */
            Generator get_return_object()
            {
                return Generator{Handle::from_promise(*this)};
            }
            /**
             * @brief 协程体启动前挂起。
             * @return 始终挂起
             */
            static std::suspend_always initial_suspend() noexcept
            {
                return {};
            }
            /**
             * @brief 协程完成后的最终挂起点。
             * @return 始终挂起
             */
            static std::suspend_always final_suspend() noexcept
            {
                return {};
            }

            /**
             * @brief 产出 @p value 并挂起。
             * @tparam ValueType 可转换为 @c T 的类型
             * @param[in] value 产出值
             * @return 挂起 awaiting 调用方
             */
            template <std::convertible_to<T> ValueType>
            std::suspend_always yield_value(ValueType &&value) noexcept
            {
                current_value = std::move(value);
                return {};
            }
            void await_transform() = delete;
            /**
             * @brief 未捕获异常时重新抛出。
             * @throws 协程内抛出的异常
             */
            [[noreturn]] static void unhandled_exception() { throw; }
            /**
             * @brief 协程正常结束；清空当前值。
             */
            void return_void()
            {
                current_value.reset();
            }

            /** @brief 最近一次 @c co_yield 的值。 */
            std::optional<T> current_value{};
        };

        /** @brief 本生成器的协程句柄类型。 */
        using Handle = std::coroutine_handle<promise_type>;

        /**
         * @brief 由句柄构造（通常由 promise 创建）。
         * @param[in] handle 协程句柄
         */
        explicit Generator(const Handle handle) : coroutine_{handle}
        {
        }

        /** @brief 空生成器。 */
        Generator() = default;
        /** @brief 销毁协程句柄。 */
        ~Generator()
        {
            if (coroutine_)
            {
                coroutine_.destroy();
            }
        }

        Generator(const Generator &) = delete;
        Generator &operator=(const Generator &) = delete;

        /**
         * @brief 移动构造；来源置空。
         * @param[in] other 被移动的生成器
         */
        Generator(Generator &&other) noexcept : coroutine_{other.coroutine_}
        {
            other.coroutine_ = {};
        }
        /**
         * @brief 移动赋值；销毁当前协程后接管 @p other 。
         * @param[in] other 被移动的生成器
         * @return @c *this
         */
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

        /** @brief 输入迭代器（基于协程句柄驱动 @c co_yield ）。 */
        class Iter
        {
        public:
            /** @brief 迭代器类别（输入迭代器）。 */
            using iterator_category = std::input_iterator_tag;
            /** @brief 元素类型。 */
            using value_type = T;
            /** @brief 迭代器差值类型。 */
            using difference_type = std::int64_t;
            /** @brief 指针类型。 */
            using pointer = T *;
            /** @brief 引用类型。 */
            using reference = T &;

            /**
             * @brief 前进：恢复协程以取得下一产出。
             * @return @c *this
             */
            Iter &operator++()
            {
                coroutine_.resume();
                return *this;
            }

            /**
             * @brief 当前产出元素的引用。
             * @return 当前 @c yield 值
             */
            const T &operator*() const
            {
                return *coroutine_.promise().current_value;
            }

            /**
             * @brief 与哨兵比较是否结束。
             * @return 无更多产出时为 @c true
             */
            bool operator==(std::default_sentinel_t) const
            {
                return !coroutine_ || !coroutine_.promise().current_value.has_value();
            }

            /**
             * @brief 与另一迭代器相等性（耗尽状态一致或值相同）。
             * @param[in] it 右操作迭代器
             * @return 是否等价
             */
            bool operator==(const Iter &it) const
            {
                const bool lv = coroutine_ && coroutine_.promise().current_value.has_value();
                const bool rv = it.coroutine_ && it.coroutine_.promise().current_value.has_value();

                if (lv && rv)
                    return *coroutine_.promise().current_value == *it.coroutine_.promise().current_value;

                // Both exhausted / default-constructed iterators compare equal (range-for end).
                return !lv && !rv;
            }

            /**
             * @brief 不等比较。
             * @param[in] it 右操作迭代器
             * @return 与 @c operator== 相反
             */
            bool operator!=(const Iter &it) const
            {
                return !(*this == it);
            }

            Iter() = default;
            /**
             * @brief 绑定协程句柄。
             * @param[in] coroutine 驱动迭代的句柄
             */
            explicit Iter(const Handle coroutine) : coroutine_{coroutine} {}

        private:
            Handle coroutine_{};
        };

        /**
         * @brief 范围 for 起点（首次恢复协程）。
         * @return 起始迭代器
         */
        Iter begin()
        {
            if (coroutine_)
            {
                coroutine_.resume();
            }
            return Iter{coroutine_};
        }

        /**
         * @brief 范围 for 终点（耗尽哨兵）。
         * @return 默认构造的结束迭代器
         */
        Iter end()
        {
            return {};
        }

    private:
        Handle coroutine_;
    };
#endif
}
