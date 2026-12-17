#pragma once

/**
 * @file Utility.hpp
 * @brief 通用工具：平台/编译器探测、源位置、堆栈、字符串拼接、类型特征等（命名空间 @c CuUtil ）。
 *
 * @par 相关宏
 * - @c CU_UTIL_USE_STD_SOURCE_LOCATION / 自动检测 @c __cpp_lib_source_location
 * - stacktrace：内部按优先级选择 @c CU_UTIL_USE_STD_STACKTRACE > @c CU_UTIL_USE_BOOST_STACKTRACE > none
 * - std：有 @c __cpp_lib_stacktrace 时自动启用（可用 @c CU_UTIL_DISABLE_STD_STACKTRACE 关掉）
 * - boost：外部指定 @c CU_UTIL_HAS_BOOST_STACKTRACE
 * - @c CU_UTIL_DISABLE_STACKTRACE ：强制 none
 * - @c CU_UTIL_PLATFORM_WINDOWS 等平台宏（由本头或构建注入）
 */

#include <array>
#include <utility>
#include <algorithm>
#include <cstdint>
#include <string>

#if defined(__has_include)
#  if __has_include(<version>)
#    include <version>
#  endif
#endif

#if defined(__cpp_lib_source_location) || (defined(__has_include) && __has_include(<source_location>))
#include <source_location>
#ifndef CU_UTIL_USE_STD_SOURCE_LOCATION
/** @brief 已启用 @c std::source_location 作为源位置实现。 */
#define CU_UTIL_USE_STD_SOURCE_LOCATION
#endif
#endif

#if defined(CU_UTIL_DISABLE_STACKTRACE)
#elif defined(__cpp_lib_stacktrace) && !defined(CU_UTIL_DISABLE_STD_STACKTRACE)
/** @brief 堆栈捕获使用 @c std::stacktrace 。 */
#define CU_UTIL_USE_STD_STACKTRACE 1
#elif defined(CU_UTIL_HAS_BOOST_STACKTRACE)
#define CU_UTIL_USE_BOOST_STACKTRACE 1
#endif

#ifdef CU_UTIL_USE_STD_STACKTRACE
#include <stacktrace>
#elif defined(CU_UTIL_USE_BOOST_STACKTRACE)
#include <boost/stacktrace.hpp>
#endif

#pragma region private

#define CuUtil__ToStringFunc(x) #x

#pragma endregion private

#pragma region public

/** @brief 将宏实参展开为字符串字面量（等价于字符串化运算符）。 */
#define CuUtil_ToString(x) CuUtil__ToStringFunc(x)
/** @brief 当前行号的字符串宏。 */
#define CuUtil_LineString CuUtil_ToString(__LINE__)

/**
 * @namespace CuUtil
 * @brief 平台/编译器探测、源位置、堆栈与编译期字符串工具。
 */
namespace CuUtil
{
	/** @brief 整数半开区间 @c [beg, end) ，供范围 for 使用。 */
	template <typename T>
	class Range
	{
		T begVal_ = 0;
		T endVal_;

	public:
		/** @brief 随机访问迭代器。 */
		class Iterator
		{
			T val_;

		public:
			/** @brief 迭代器类别。 */
			using iterator_category = std::random_access_iterator_tag;
			/** @brief 值类型。 */
			using value_type = T;
			/** @brief 差值类型。 */
			using difference_type = int64_t;
			/** @brief 指针类型。 */
			using pointer = const T*;
			/** @brief 引用类型。 */
			using reference = const T&;

			/** @brief 默认构造（值为 0）。 */
			Iterator() : val_(0) {}
			/** @brief 构造指向 @p val 的迭代器。 @param[in] val 当前值。 */
			Iterator(T val) : val_(val) {}

			/** @brief 前缀自增。 @return 自增后的引用。 */
			Iterator& operator++()
			{
				++val_;
				return *this;
			}

			/** @brief 相等。 @param[in] other 另一侧。 @return 值是否相等。 */
			bool operator==(Iterator other) const { return val_ == other.val_; }
			/** @brief 不等。 @param[in] other 另一侧。 @return 是否不等。 */
			bool operator!=(Iterator other) const { return !(*this == other); }
			/** @brief 小于。 @param[in] other 另一侧。 @return 序比较结果。 */
			bool operator<(Iterator other) const { return val_ < other.val_; }

			/** @brief 解引用。 @return 当前值引用。 */
			reference operator*() const { return val_; }
			/** @brief 值相加。 @param[in] other 另一迭代器。 @return 两迭代器当前值之和。 */
			value_type operator+(Iterator other) const { return val_ + other.val_; }
			/** @brief 迭代器间距。 @param[in] other 另一迭代器。 @return 差值。 */
			difference_type operator-(Iterator other) const { return val_ - other.val_; }
		};

		/** @brief @c [0, count) 区间。 @param[in] count 上界（不含）。 */
		Range(T count) : endVal_(count) {}
		/** @brief @c [start, start+count) 。 @param[in] start 起点。 @param[in] count 长度。 */
		Range(T start, T count) : begVal_(start), endVal_(start + count) {}

		/** @brief 起始迭代器。 @return 指向起点的迭代器。 */
		Iterator begin() { return Iterator(begVal_); }
		/** @brief 末尾迭代器。 @return 指向终点的迭代器。 */
		Iterator end() { return Iterator(endVal_); }
	};

	namespace Variant
	{
		/** @brief @c std::visit 用多态函数对象合并。 */
				template <typename... Func>
		struct Visitor : Func...
		{
			using Func::operator()...;
		};
		/**
		 * @brief @c Visitor 的 CTAD 引导。
		 * @tparam Func 可调用对象类型。
		 * @return 推导的 @c Visitor 类型。
		 */
		template <typename... Func>
		Visitor(Func...) -> Visitor<Func...>;
	}

	/** @brief 编译期字符串拼接、修剪与长度计算工具。 */
	namespace String
	{
		/** @brief 求编译期字符串或 @c std::array 有效长度。 */
		template <typename>
		struct Length
		{
		};
		/** @brief @c std::array 长度（不含结尾空字符）。 */
		template <typename T, std::size_t S>
		struct Length<std::array<T, S>>
		{
			/** @brief 有效字符数（不含结尾空字符）。 @return @c S-1 。 */
			constexpr static size_t Value() { return S - 1; }
		};
		/** @brief 常量 @c std::array 长度。 */
		template <typename T, std::size_t S>
		struct Length<const std::array<T, S>>
		{
			/** @brief 有效字符数。 @return @c S-1 。 */
			constexpr static size_t Value() { return S - 1; }
		};
		/** @brief 常量 @c std::array 左值引用长度。 */
		template <typename T, std::size_t S>
		struct Length<const std::array<T, S> &>
		{
			/** @brief 有效字符数。 @return @c S-1 。 */
			constexpr static size_t Value() { return S - 1; }
		};
		/** @brief @c std::array 右值引用长度。 */
		template <typename T, std::size_t S>
		struct Length<std::array<T, S> &&>
		{
			/** @brief 有效字符数。 @return @c S-1 。 */
			constexpr static size_t Value() { return S - 1; }
		};
		/** @brief C 字符串数组长度（不含 @c \\0 ）。 */
		template <typename T, std::size_t S>
		struct Length<const T (&)[S]>
		{
			/** @brief 有效字符数。 @return @c S-1 。 */
			constexpr static size_t Value() { return S - 1; }
		};

		/**
		 * @brief 将 C 字符串数组拷贝为 @c std::array 。
		 * @tparam T 字符类型。
		 * @tparam S 数组长度（含 @c \\0 ）。
		 * @param[in] str 源字面量数组。
		 * @return 内容相同的 @c std::array 。
		 */
		template <typename T, size_t S>
		constexpr std::array<T, S> ToBuffer(const T (&str)[S])
		{
			std::array<T, S> buf{};
			for (size_t i = 0; i < S; ++i)
			{
				buf[i] = str[i];
			}
			return buf;
		}

		/**
		 * @brief 恒等：已是 @c std::array 时直接返回。
		 * @tparam T 元素类型。
		 * @tparam S 数组长度。
		 * @param[in] str 输入数组。
		 * @return 同一数组副本。
		 */
		template <typename T, size_t S>
		constexpr std::array<T, S> ToBuffer(std::array<T, S> str)
		{
			return str;
		}

		/** @brief 从编译期字符串类型提取元素字符类型。 */
		template <typename>
		struct GetCharType;
		/** @brief C 字符数组元素类型。 */
		template <typename T, size_t S>
		struct GetCharType<const T (&)[S]>
		{
			/** @brief 字符元素类型。 */
			using Type = T;
		};
		/** @brief @c std::array 元素类型。 */
		template <typename T, size_t S>
		struct GetCharType<std::array<T, S>>
		{
			/** @brief 字符元素类型。 */
			using Type = T;
		};
		/** @brief 常量 @c std::array 元素类型。 */
		template <typename T, size_t S>
		struct GetCharType<const std::array<T, S>>
		{
			/** @brief 字符元素类型。 */
			using Type = T;
		};
		/** @brief 常量 @c std::array 引用元素类型。 */
		template <typename T, size_t S>
		struct GetCharType<const std::array<T, S> &>
		{
			/** @brief 字符元素类型。 */
			using Type = T;
		};
		/** @brief @c std::array 右值元素类型。 */
		template <typename T, size_t S>
		struct GetCharType<std::array<T, S> &&>
		{
			/** @brief 字符元素类型。 */
			using Type = T;
		};

		namespace Detail
		{
			template <size_t BufLength, typename T, size_t S>
			constexpr void CombineAppend(size_t &idx, std::array<char, BufLength> &buf, const std::array<T, S> &str)
			{
				constexpr auto len = S - 1;
				for (size_t i = 0; i < len; ++i)
				{
					buf[idx + i] = str[i];
				}
				idx += len;
			}
		}

#ifdef __cpp_consteval
/** @brief 编译期函数修饰：支持 @c consteval 时用 consteval，否则为 @c constexpr 。 */
#define CuUtil_CONSTEVAL consteval
#else
/** @brief 编译期函数修饰：编译器无 @c consteval 时回退为 @c constexpr 。 */
#define CuUtil_CONSTEVAL constexpr
#endif

		/**
		 * @brief 编译期首尾拼接多个字符串片段。
		 * @tparam Args 编译期字符串或 @c std::array 。
		 * @param[in] args 待拼接片段。
		 * @return 以空字符结尾的 @c std::array 缓冲区。
		 */
		template <typename... Args>
        CuUtil_CONSTEVAL auto Combine(Args &&...args)
		{
			constexpr auto length = (Length<Args>::Value() + ...);

			std::array<typename GetCharType<decltype(std::get<0>(std::forward_as_tuple(std::forward<Args>(args)...)))>::Type, length + 1> buf{};

			size_t i = 0;
			(Detail::CombineAppend(i, buf, ToBuffer(std::forward<Args>(args))), ...);
			buf[length] = 0;
			return buf;
		}

		namespace Detail
		{
			template <size_t BufLength, typename DT, size_t DS, typename ST, size_t SS>
			constexpr void JoinAppend(size_t& idx, std::array<char, BufLength>& buf, const std::array<DT, DS>& de, const std::array<ST, SS>& str)
			{
				if (idx != 0)
				{
					constexpr auto len = DS - 1;
					for (size_t i = 0; i < len; ++i)
					{
						buf[idx + i] = de[i];
					}
					idx += len;
				}

				constexpr auto len = SS - 1;
				for (size_t i = 0; i < len; ++i)
				{
					buf[idx + i] = str[i];
				}
				idx += len;
			}
		}

		/**
		 * @brief 编译期用分隔串连接多个片段。
		 * @tparam Str 分隔符字符串类型。
		 * @tparam Args 各段字符串类型。
		 * @param[in] str 段间分隔符。
		 * @param[in] args 各段内容。
		 * @return 拼接后的空结尾数组。
		 */
		template <typename Str, typename... Args>
		CuUtil_CONSTEVAL auto Join(Str&& str, Args &&...args)
		{
			constexpr auto length = (Length<Args>::Value() + ...) + ((sizeof...(Args)) - 1) * Length<Str>::Value();

			std::array<typename GetCharType<decltype(std::get<0>(std::forward_as_tuple(std::forward<Args>(args)...)))>::Type, length + 1> buf{};

			const auto de = ToBuffer(std::forward<Str>(str));
			size_t i = 0;
			(Detail::JoinAppend(i, buf, de, ToBuffer(std::forward<Args>(args))), ...);
			buf[length] = 0;
			return buf;
		}

		/**
		 * @brief 编译期重复同一字符串 @p N 次。
		 * @tparam N 重复次数。
		 * @tparam T 源字符串类型。
		 * @param[in] str 待重复的片段。
		 * @return 拼接结果数组。
		 */
		template <size_t N, typename T>
		CuUtil_CONSTEVAL auto Repeat(T &&str)
		{
			constexpr auto length = N * Length<T>::Value();

			std::array<typename GetCharType<T>::Type, length + 1> buf{};

			size_t idx = 0;
			for (size_t i = 0; i < N; ++i)
			{
				Detail::CombineAppend(idx, buf, ToBuffer(std::forward<T>(str)));
			}

			buf[length] = 0;
			return buf;
		}

		/**
		 * @brief 编译期反转字符序列（保留结尾 @c \\0 ）。
		 * @tparam T 字符类型。
		 * @tparam S 缓冲区长度。
		 * @param[in] str 输入数组。
		 * @return 反转后的新数组。
		 */
		template <typename T, size_t S>
		CuUtil_CONSTEVAL auto Reverse(const std::array<T, S> &str)
		{
			std::array<T, S> buf{};
			buf[S - 1] = 0;

			for (size_t i = 0; i != S - 1; ++i)
			{
				buf[S - 1 - 1 - i] = str[i];
			}

			return buf;
		}

		/** @brief 子串/修剪中表示“不限制”的长度哨兵（@c size_t(-1) ）。 */
		static constexpr auto Nop = static_cast<size_t>(-1);

		/**
		 * @brief 从编译期字符串截取固定长度子串。
		 * @tparam Length 结果有效长度（不含 @c \\0 ）。
		 * @tparam T 字符类型。
		 * @tparam S 源数组长度。
		 * @param[in] str 源缓冲区。
		 * @param[in] begin 起始下标。
		 * @return 长度为 @p Length 的新数组。
		 */
		template <size_t Length, typename T, size_t S>
		constexpr auto SubString(const std::array<T, S> &str, const size_t begin)
		{
			std::array<T, Length + 1> buf{};

			size_t bufIdx = 0;
			for (size_t i = begin; i != begin + Length; ++i, ++bufIdx)
			{
				buf[bufIdx] = str[i];
			}
			buf[bufIdx] = 0;

			return buf;
		}

		namespace Detail
		{
			template <typename T, size_t S>
			constexpr size_t TrimEndImplGetEndPos(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
			{
				for (int64_t i = static_cast<int64_t>(end) - 1; i >= static_cast<int64_t>(begin); --i)
				{
					if (ch != str[i])
					{
						return i + 1;
					}
				}

				return begin;
			}
		}

		/**
		 * @brief 计算去掉尾部 @p ch 后的长度。
		 * @param[in] str 源数组。
		 * @param[in] begin 半开区间起点。
		 * @param[in] end 半开区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return 修剪后区间长度。
		 */
		template <typename T, size_t S>
		constexpr size_t TrimEndLength(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			const auto subEnd = Detail::TrimEndImplGetEndPos(str, begin, end, ch);
			return subEnd - begin;
		}

		/**
		 * @brief 去掉尾部 @p ch 并写入固定长度缓冲区。
		 * @tparam ResultLength 输出有效长度。
		 * @param[in] str 源数组。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return 修剪后的新数组。
		 */
		template <size_t ResultLength, typename T, size_t S>
		constexpr auto TrimEnd(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			const auto subEnd = Detail::TrimEndImplGetEndPos(str, begin, end, ch);

			std::array<T, ResultLength + 1> buf{};

			size_t bufIdx = 0;
			for (size_t i = begin; i != subEnd; ++i, ++bufIdx)
			{
				buf[bufIdx] = str[i];
			}
			buf[bufIdx] = 0;

			return buf;
		}

		/**
		 * @brief 去掉尾部 @p ch 后的新区间终点下标（相对原缓冲）。
		 * @param[in] str 源数组。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return 修剪后尾后位置。
		 */
		template <typename T, size_t S>
		constexpr size_t TrimEnd(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			return Detail::TrimEndImplGetEndPos(str, begin, end, ch);
		}

		namespace Detail
		{
			template <typename T, size_t S>
			constexpr size_t TrimBeginImplGetBeginPos(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
			{
				for (size_t i = begin; i != end; ++i)
				{
					if (ch != str[i])
					{
						return i;
					}
				}
				return end;
			}
		}

		/**
		 * @brief 去掉首部 @p ch 后的长度。
		 * @param[in] str 源数组。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return 修剪后长度。
		 */
		template <typename T, size_t S>
		constexpr size_t TrimBeginImplGetLen(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			const auto subBegin = Detail::TrimBeginImplGetBeginPos(str, begin, end, ch);
			return end - subBegin;
		}

		/**
		 * @brief 去掉首部 @p ch 并写入固定长度缓冲区。
		 * @tparam ResultLength 输出有效长度。
		 * @param[in] str 源数组。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return 新数组。
		 */
		template <size_t ResultLength, typename T, size_t S>
		constexpr auto TrimBegin(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			constexpr auto subBegin = Detail::TrimBeginImplGetBeginPos(str, begin, end, ch);

			std::array<T, ResultLength + 1> buf{};

			size_t bufIdx = 0;
			for (size_t i = subBegin; i != end; ++i, ++bufIdx)
			{
				buf[bufIdx] = str[i];
			}
			buf[bufIdx] = 0;

			return buf;
		}

		/**
		 * @brief 去掉首部 @p ch 后的新起点下标。
		 * @param[in] str 源数组。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return 修剪后起始下标。
		 */
		template <typename T, size_t S>
		constexpr size_t TrimBegin(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			return Detail::TrimBeginImplGetBeginPos(str, begin, end, ch);
		}

		/** @brief 修剪结果在原缓冲区上的半开区间。 */
		struct SubRange
		{
			size_t Begin; /**< 半开区间起点下标。 */
			size_t End;   /**< 半开区间终点下标。 */
		};

		/**
		 * @brief 去掉两端 @p ch ，返回在原缓冲上的半开区间。
		 * @param[in] str 源数组。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return @c SubRange 起止下标。
		 */
		template <typename T, size_t S>
		constexpr auto Trim(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			const auto subBegin = TrimBegin(str, begin, end, ch);
			const auto subEnd = TrimEnd(str, subBegin, end, ch);
			return SubRange{subBegin, subEnd};
		}

		/**
		 * @brief 两端修剪后的长度。
		 * @param[in] str 源数组。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return 字符个数。
		 */
		template <typename T, size_t S>
		constexpr size_t TrimLength(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			const auto rng = Trim(str, begin, end, ch);
			return rng.End - rng.Begin;
		}

		/**
		 * @brief 两端修剪后拷贝为固定长度数组。
		 * @tparam ResultLength 输出有效长度。
		 * @param[in] str 源数组。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] ch 待剥除字符。
		 * @return 新数组。
		 */
		template <size_t ResultLength, typename T, size_t S>
		constexpr auto Trim(const std::array<T, S> &str, const size_t begin, const size_t end, const T ch)
		{
			const auto rng = Trim(str, begin, end, ch);

			return SubString<ResultLength>(str, rng.Begin);
		}
	}

	/** @brief 判断 @c T 是否等于 @c Types 中某一类型。 */
	template <typename T, typename... Types>
	inline constexpr bool IsAnyOfV = std::disjunction_v<std::is_same<T, Types>...>;

	/**
	 * @brief 枚举安全转底层整数。
	 * @tparam T 枚举类型。
	 * @param[in] v 枚举值。
	 * @return 对应底层整数。
	 */
	template <typename T, std::enable_if_t<std::is_enum_v<T>, bool> = true>
		std::underlying_type_t<T> ToUnderlying(T v)
	{
		return static_cast<std::underlying_type_t<T>>(v);
	}

	/**
	 * @brief 拷贝 @p n 个元素到可迭代或可 @c resize 的容器。
	 * @tparam Ret 目标容器类型。
	 * @tparam It 输入迭代器类型。
	 * @param[in] begin 源起始迭代器。
	 * @param[in] n 元素个数。
	 * @return 填充后的容器。
	 */
	template <typename Ret, typename It>
		Ret CopyN(It&& begin, const size_t n)
	{
		Ret ret{};
		if constexpr (requires { ret.resize(n); })
		{
			ret.resize(n);
		}
		std::copy_n(begin, n, std::begin(ret));
		return ret;
	}

	namespace Convert
	{
		/** @brief 从编译期字符数组切片解析无符号整数（支持 10/16 进制）。 */
		/**
		 * @brief 无符号整数：从编译期字符数组切片解析。
		 * @tparam T 无符号整数类型。
		 * @tparam Ct 字符类型。
		 * @tparam Cs 数组长度。
		 * @param[in] str 源缓冲。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] base 进制（10 或 16）。
		 * @return 解析值；非法进制返回 @c (T)-1 。
		 */
		template <typename T, typename Ct, size_t Cs, std::enable_if_t<IsAnyOfV<T, uint8_t, uint16_t, uint32_t, uint64_t>, bool> = true>
		constexpr T ToIntegral(const std::array<Ct, Cs> &str, size_t begin, const size_t end, const int base = 10)
		{
			const auto len = end - begin;

			if (base == 10)
			{
				T val = 0;
				for (auto i = static_cast<int64_t>(begin); i < static_cast<int64_t>(end); ++i)
				{
					val *= 10;
					val += str[i] - '0';
				}
				return val;
			}
			else if (base == 16)
			{
				if (len > 2 && str[begin] == '0' && (str[begin + 1] == 'x' || str[begin + 1] == 'X'))
					begin += 2;

				T val = 0;
				for (auto i = static_cast<int64_t>(begin); i < static_cast<int64_t>(end); ++i)
				{
					val *= 16;
					if (const auto ch = str[i]; ch >= 'a' && ch <= 'f')
					{
						val += ch - 'a' + 10;
					}
					else if (ch >= 'A' && ch <= 'F')
					{
						val += ch - 'A' + 10;
					}
					else
					{
						val += ch - '0';
					}
				}
				return val;
			}

			return -1;
		}

		/**
		 * @brief 有符号整数：从编译期字符数组切片解析。
		 * @tparam T 有符号整数类型。
		 * @param[in] str 源缓冲。
		 * @param[in] begin 区间起点。
		 * @param[in] end 区间终点。
		 * @param[in] base 进制（10 或 16）。
		 * @return 解析值；非法进制返回 @c (T)-1 。
		 */
		template <typename T, typename Ct, size_t Cs, std::enable_if_t<IsAnyOfV<T, int8_t, int16_t, int32_t, int64_t>, bool> = true>
		constexpr T ToIntegral(const std::array<Ct, Cs> &str, size_t begin, const size_t end, const int base = 10)
		{
			const auto len = end - begin;

			if (base == 10)
			{
				T val = 0;
				bool negFlag = str[begin] == '-';
				if (str[begin] == '-' || str[begin] == '+')
					begin++;

				for (auto i = static_cast<int64_t>(begin); i != static_cast<int64_t>(end); ++i)
				{
					val *= 10;
					val += str[i] - '0';
				}
				return negFlag ? -val : val;
			}
			else if (base == 16)
			{
				return static_cast<T>(ToIntegral<std::make_unsigned_t<T>>(str, begin, end, base));
			}

			return -1;
		}
	}

	namespace Source
	{
		namespace Detail
		{
			template <typename T, size_t S>
			CuUtil_CONSTEVAL size_t GetFilenameOffset(const T (&str)[S])
			{
				for (size_t i = S - 1; i > 0; --i)
				{
					if (str[i] == '/' || str[i] == '\\')
					{
						return i + 1;
					}
				}

				return 0;
			}

			template <size_t Offset, typename T, size_t S>
			CuUtil_CONSTEVAL auto GetFilenameImpl(const T (&str)[S])
			{
				std::array<T, S - Offset> buf{};
				for (size_t i = 0; i < buf.size(); ++i)
				{
					buf[i] = str[Offset + i];
				}
				return buf;
			}
		}

#ifndef CU_UTIL_USE_STD_SOURCE_LOCATION
		/** @brief 无 @c std::source_location 时的最小源位置类型。 */
				struct SourceLocation {
			constexpr SourceLocation() = default;

			constexpr SourceLocation(const uint_least32_t line,
				const char* const file,
				const char* const function = "<unknown function>") noexcept : line_(line), file_(file), function_(function) {}

			constexpr uint_least32_t line() const noexcept {
				return line_;
			}
			constexpr uint_least32_t column() const noexcept {
				return 0;
			}
			constexpr const char* file_name() const noexcept {
				return file_;
			}
			constexpr const char* function_name() const noexcept {
				return function_;
			}

		private:
			uint_least32_t line_{};
			const char* file_ = "";
			const char* function_ = "";
		};
#endif

		/** @brief 源位置类型别名。 */
		using SourceLocationType =
#ifdef CU_UTIL_USE_STD_SOURCE_LOCATION
			std::source_location;
#else
			SourceLocation;
#endif

#ifdef CU_UTIL_USE_STD_SOURCE_LOCATION
/** @brief 当前源位置（@c std::source_location ）。 */
#define CuUtil_SourceCurrent std::source_location::current()
#else
/** @brief 当前源位置（回退实现）。 */
#define CuUtil_SourceCurrent CuUtil::Source::SourceLocation(__LINE__, __FILE__)
#endif

/**
 * @brief 从编译期路径字面量截取无目录文件名。
 * @param[in] path 如 @c __FILE__ 的字符数组。
 */
#define CuUtil_GetFilename(path) CuUtil::Source::Detail::GetFilenameImpl<CuUtil::Source::Detail::GetFilenameOffset(path)>(path)
/** @brief 当前翻译单元文件名（无路径）。 */
#define CuUtil_Filename CuUtil_GetFilename(__FILE__)
	}

	namespace Stacktrace
	{
		/** @brief 堆栈捕获包装（std 或 boost 或占位）。 */
		struct Stacktrace
		{
#ifdef CU_UTIL_USE_STD_STACKTRACE
			decltype(std::stacktrace::current()) Native{}; /**< 标准库堆栈对象。 */
#elif defined(CU_UTIL_USE_BOOST_STACKTRACE)
			boost::stacktrace::stacktrace Native{}; /**< Boost 堆栈对象。 */
#endif

			/** @brief 捕获当前线程堆栈。 @return 含原生堆栈对象的包装。 */
			static Stacktrace Current()
			{
				Stacktrace st{};
#ifdef CU_UTIL_USE_STD_STACKTRACE
				st.Native = std::stacktrace::current();
#elif defined(CU_UTIL_USE_BOOST_STACKTRACE)
				st.Native = boost::stacktrace::stacktrace();
#endif
				return st;
			}

			/** @brief 堆栈文本表示。 @return 多行或单行字符串；无后端时为占位文本。 */
			std::string ToString() const
			{
#ifdef CU_UTIL_USE_STD_STACKTRACE
				return std::to_string(Native);
#elif defined(CU_UTIL_USE_BOOST_STACKTRACE)
				return boost::stacktrace::to_string(Native);
#else
				return std::string{"<unknown stack>"};
#endif
			}
		};
	}

#if defined(DEBUG) || defined(_DEBUG)
/** @brief 仅在 Debug 配置下生效的断言宏。 */
#define CuUtil_Assert_DebugOnly(expr, ex) CuUtil_Assert(expr, ex)
#else
/** @brief Release 下展开为空。 */
#define CuUtil_Assert_DebugOnly(expr, ex)
#endif

	/** @brief 运行时平台枚举；编译期定义 @c CU_UTIL_PLATFORM_* 。 */
	enum class Platform
	{
		Other = 0,
		Windows = 1,
		Linux = 2,
		Macintosh = 3,
		Native =
#if __linux__
			Linux
#elif defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__) || defined(_WIN64)
			Windows
#elif __APPLE__
			Macintosh
#else
			Other
#endif
	};

#if __linux__
/** @brief 目标平台为 Linux 时定义。 */
#define CU_UTIL_PLATFORM_LINUX
#elif defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__) || defined(_WIN64)
/** @brief 目标平台为 Windows 时定义。 */
#define CU_UTIL_PLATFORM_WINDOWS
#elif __APPLE__
/** @brief 目标平台为 macOS 时定义。 */
#define CU_UTIL_PLATFORM_MACINTOSH
#else
/** @brief 其它/未知平台时定义。 */
#define CU_UTIL_PLATFORM_OTHER
#endif

	/** @brief 运行时编译器枚举；编译期定义 @c CU_UTIL_COMPILER_* 。 */
	enum class Compiler
	{
		Other = 0,
		MSVC = 1,
		GCC = 2,
		CLANG = 3,
		Native =
#if defined(__clang__)
			CLANG
#elif defined(__GNUC__) || defined(__GNUG__)
			GCC
#elif defined(_MSC_VER)
			MSVC
#else
			Other
#endif
	};

#if defined(__clang__)
/** @brief 使用 Clang 系列编译器时定义。 */
#define CU_UTIL_COMPILER_CLANG
#elif defined(__GNUC__) || defined(__GNUG__)
/** @brief 使用 GCC 时定义。 */
#define CU_UTIL_COMPILER_GCC
#elif defined(_MSC_VER)
/** @brief 使用 MSVC 时定义。 */
#define CU_UTIL_COMPILER_MSVC
#else
/** @brief 未识别的编译器工具链时定义。 */
#define CU_UTIL_COMPILER_OTHER
#endif
}

#pragma endregion public
