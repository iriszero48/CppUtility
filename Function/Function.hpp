#pragma once

/**
 * @file Function.hpp
 * @brief 函数式/容器算法封装（命名空间 @c CuFunc ）。
 */

#include <algorithm>
#include <array>
#include <functional>
#include <iterator>
#include <numeric>
#include <optional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include <stdexcept>

#undef min
#undef max

/**
 * @namespace CuFunc
 * @brief 函数式算子与不可变序列 @c Array （LINQ 风格算法）。
 */
namespace CuFunc
{
	namespace __Detail
	{
		template <typename... Args>
		std::string Combine(Args &&...args)
		{
			std::string buf{};
			(buf.append(args), ...);
			return buf;
		}

		template <typename T, size_t S>
		constexpr const char *GetFilename(const T (&str)[S], size_t i = S - 1)
		{
			for (; i > 0; --i)
				if (str[i] == '/' || str[i] == '\\')
					return &str[i + 1];
			return str;
		}
	} // namespace __Detail

	/** @brief CuFunc 模块基础异常。 */
	class Exception : public std::runtime_error
	{
	public:
		using std::runtime_error::runtime_error;
	};

	/** @brief 数据序列/查询相关错误。 */
	class DataException : public Exception
	{
	public:
		using Exception::Exception;
	};

#define CuFunc__Ex(ex, ...)                                                                                           \
	ex(__Detail::Combine("[", __Detail::GetFilename(__FILE__), ":", std::to_string(__LINE__), "] ", "[", __FUNCTION__, \
						 "] ", "[" #ex "] ", __VA_ARGS__))

#define CuFunc__EmptySeqException CuFunc__Ex(DataException, "data sequence has zero elements")
#define CuFunc__OneElementException CuFunc__Ex(DataException, "data does not have precisely one element")
#define CuFunc__NotFoundException \
	CuFunc__Ex(DataException, "no element returns true when evaluated by the predicate")
#define CuFunc__OutOfRangeException \
	CuFunc__Ex(DataException, "count exceeds the number of elements in the sequence")

	/**
	 * @brief 组合零个可调用对象（恒等）。
	 * @tparam Func 可调用类型
	 * @param[in] func 待转发的可调用对象
	 * @return 转发后的 @p func
	 */
	template <typename Func>
	decltype(auto) Combine(Func &&func)
	{
		return func;
	}

	/**
	 * @brief 右结合组合多个一元可调用对象。
	 * @tparam Func 链首可调用对象类型
	 * @tparam Tr 其余可调用对象类型
	 * @param[in] func 链首函数
	 * @param[in] tr 其余函数（右结合折叠）
	 * @return 组合后的可调用对象
	 */
	template <typename Func, typename... Tr>
	decltype(auto) Combine(Func &&func, Tr &&...tr)
	{
		return [func, tail = Combine(tr...)](auto &&...x)
		{ return tail(func(x...)); };
	}

#define CuFunc__Make2Operator(op, stdOp)                                       \
	template <typename T>                                              \
	struct op##L                                                       \
	{                                                                  \
		/** @brief 已绑定的左操作数。 */                                \
		T Val;                                                         \
		/** @brief 用 @p val 绑定左操作数。 @param[in] val 左操作数 */   \
		op##L(const T &val) : Val(val)                                 \
		{                                                              \
		}                                                              \
		template <typename V>                                          \
		/** @brief 以 @c Val 为左操作数运算。                           \
		 *  @tparam V 右操作数类型                                       \
		 *  @param[in] v 右操作数                                        \
		 *  @return 运算结果 */                                         \
		[[nodiscard]] constexpr decltype(auto) operator()(V &&v) const \
		{                                                              \
			return stdOp(Val, v);                                      \
		}                                                              \
	};                                                                 \
	template <typename T>                                              \
	struct op##R                                                       \
	{                                                                  \
		/** @brief 已绑定的右操作数。 */                                \
		T Val;                                                         \
		/** @brief 用 @p val 绑定右操作数。 @param[in] val 右操作数 */   \
		op##R(const T &val) : Val(val)                                 \
		{                                                              \
		}                                                              \
		template <typename V>                                          \
		/** @brief 以 @c Val 为右操作数运算。                           \
		 *  @tparam V 左操作数类型                                       \
		 *  @param[in] v 左操作数                                        \
		 *  @return 运算结果 */                                         \
		[[nodiscard]] constexpr decltype(auto) operator()(V &&v) const \
		{                                                              \
			return stdOp(v, Val);                                      \
		}                                                              \
	};

#pragma region IncrementDecrement
	/** @brief 前置自增算子 @c ++v 。 */
	struct Increment
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v 操作数
		 * @return 运算结果
		 */
		template <typename T>
		[[nodiscard]] constexpr decltype(auto) operator()(T &v) const
		{
			return ++v;
		}
	};

	/** @brief 前置自减算子 @c --v 。 */
	struct Decrement
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v 操作数
		 * @return 运算结果
		 */
		template <typename T>
		[[nodiscard]] constexpr decltype(auto) operator()(T &v) const
		{
			return --v;
		}
	};
#pragma endregion IncrementDecrement

#pragma region Arithmetic
	/** @brief 加一数的一元算子。 */
	struct PlusOne
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v 操作数
		 * @return 运算结果
		 */
		template <typename T>
		[[nodiscard]] constexpr decltype(auto) operator()(T v) const
		{
			return v + T{1};
		}
	};

	/** @brief 减一数的一元算子。 */
	struct MinusOne
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v 操作数
		 * @return 运算结果
		 */
		template <typename T>
		[[nodiscard]] constexpr decltype(auto) operator()(T v) const
		{
			return v - T{1};
		}
	};

	/** @brief 一元正号。 */
	struct UnaryPlus
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v 操作数
		 * @return 运算结果
		 */
		template <typename T>
		[[nodiscard]] constexpr decltype(auto) operator()(T &&v) const
		{
			return +v;
		}
	};

	/** @brief 一元负号。 */
	struct UnaryMinus
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v 操作数
		 * @return 运算结果
		 */
		template <typename T>
		[[nodiscard]] constexpr decltype(auto) operator()(T &&v) const
		{
			return -v;
		}
	};

	/** @brief 标准加法 @c std::plus 及偏应用包装。 */
	using Plus = std::plus<>;
	CuFunc__Make2Operator(Plus, std::plus<>());

	/** @brief 减法。 */
	using Minus = std::minus<>;
	CuFunc__Make2Operator(Minus, std::minus<>());

	/** @brief 乘法。 */
	using Multiplies = std::multiplies<>;
	CuFunc__Make2Operator(Multiplies, std::multiplies<>());

	/** @brief 除法。 */
	using Divides = std::divides<>;
	CuFunc__Make2Operator(Divides, std::divides<>());

	/** @brief 取模。 */
	using Modulus = std::modulus<>;
	CuFunc__Make2Operator(Modulus, std::modulus<>());

	/** @brief 按位取反。 */
	using BitNot = std::bit_not<>;

	/** @brief 按位与。 */
	using BitAnd = std::bit_and<>;
	CuFunc__Make2Operator(BitAnd, std::bit_and<>());

	/** @brief 按位或。 */
	using BitOr = std::bit_or<>;
	CuFunc__Make2Operator(BitOr, std::bit_or<>());

	/** @brief 按位异或。 */
	using BitXor = std::bit_xor<>;
	CuFunc__Make2Operator(BitXor, std::bit_xor<>());

	/** @brief 左移算子。 */
	struct BitLeftShift
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v1 操作数
		 * @param[in] v2 操作数
		 * @return 运算结果
		 */
		template <typename T1, typename T2>
		[[nodiscard]] constexpr decltype(auto) operator()(T1 &&v1, T2 &&v2) const
		{
			return v1 << v2;
		}
	};
	CuFunc__Make2Operator(BitLeftShift, BitLeftShift());

	/** @brief 右移算子。 */
	struct BitRightShift
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v1 操作数
		 * @param[in] v2 操作数
		 * @return 运算结果
		 */
		template <typename T1, typename T2>
		[[nodiscard]] constexpr decltype(auto) operator()(T1 &&v1, T2 &&v2) const
		{
			return v1 >> v2;
		}
	};
	CuFunc__Make2Operator(BitRightShift, BitRightShift());
#pragma endregion Arithmetic

#pragma region Logical
	/** @brief 逻辑非。 */
	using LogicalNot = std::logical_not<>;

	/** @brief 逻辑与。 */
	using LogicalAnd = std::logical_and<>;
	CuFunc__Make2Operator(LogicalAnd, std::logical_and<>());

	/** @brief 逻辑或。 */
	using LogicalOr = std::logical_or<>;
	CuFunc__Make2Operator(LogicalOr, std::logical_or<>());
#pragma endregion Logical

#pragma region Comparison
	/** @brief 相等比较。 */
	using Equal = std::equal_to<>;
	CuFunc__Make2Operator(Equal, std::equal_to<>());

	/** @brief 不等比较。 */
	using NotEqual = std::not_equal_to<>;
	CuFunc__Make2Operator(NotEqual, std::not_equal_to<>());

	/** @brief 大于比较。 */
	using Greater = std::greater<>;
	CuFunc__Make2Operator(Greater, std::greater<>());

	/** @brief 小于比较。 */
	using Less = std::less<>;
	CuFunc__Make2Operator(Less, std::less<>());

	/** @brief 大于等于。 */
	using GreaterEqual = std::greater_equal<>;
	CuFunc__Make2Operator(GreaterEqual, std::greater_equal<>());

	/** @brief 小于等于。 */
	using LessEqual = std::less_equal<>;
	CuFunc__Make2Operator(LessEqual, std::less_equal<>());
#pragma endregion Comparison

#pragma region MemberAccess
	/** @brief 二元下标 @c v1[v2] 。 */
	struct Subscript
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v1 操作数
		 * @param[in] v2 操作数
		 * @return 运算结果
		 */
		template <typename T1, typename T2>
		[[nodiscard]] constexpr decltype(auto) operator()(T1 &&v1, T2 &&v2) const
		{
			return v1[v2];
		}
	};
	CuFunc__Make2Operator(Subscript, Subscript{});

	/** @brief 解引用 @c *v 。 */
	struct Indirection
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v 操作数
		 * @return 运算结果
		 */
		template <typename T>
		[[nodiscard]] constexpr decltype(auto) operator()(T &&v) const
		{
			return *v;
		}
	};

	/** @brief 取地址 @c &v 。 */
	struct AddressOf
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v 操作数
		 * @return 运算结果
		 */
		template <typename T>
		[[nodiscard]] constexpr decltype(auto) operator()(T &&v) const
		{
			return &v;
		}
	};
#pragma endregion MemberAccess

#pragma region Special
	/** @brief 逗号算子 @c v1, v2 。 */
	struct Comma
	{
		/**
		 * @brief 函数调用运算符。
		 * @param[in] v1 操作数
		 * @param[in] v2 操作数
		 * @return 运算结果
		 */
		template <typename T1, typename T2>
		[[nodiscard]] constexpr decltype(auto) operator()(T1 &&v1, T2 &&v2) const
		{
			return v1, v2;
		}
	};
	CuFunc__Make2Operator(Comma, Comma{});

	/** @brief 静态转换到 @c T 。 */
	template <typename T>
	struct StaticCast
	{
		/**
		 * @brief 执行 @c static_cast<T> 。
		 * @tparam V 源类型
		 * @param[in] v 待转换值
		 * @return 转换结果
		 */
		template <typename V>
		constexpr decltype(auto) operator()(V &&v) const
		{
			return static_cast<T>(v);
		}
	};

	/** @brief 动态转换到 @c T 。 */
	template <typename T>
	struct DynamicCast
	{
		/**
		 * @brief 执行 @c dynamic_cast<T> 。
		 * @tparam V 源类型
		 * @param[in] v 待转换值
		 * @return 转换结果
		 */
		template <typename V>
		constexpr decltype(auto) operator()(V &&v) const
		{
			return dynamic_cast<T>(v);
		}
	};

	/** @brief 常量转换到 @c T 。 */
	template <typename T>
	struct ConstCast
	{
		/**
		 * @brief 执行 @c const_cast<T> 。
		 * @tparam V 源类型
		 * @param[in] v 待转换值
		 * @return 转换结果
		 */
		template <typename V>
		constexpr decltype(auto) operator()(V &&v) const
		{
			return const_cast<T>(v);
		}
	};

	/** @brief 重解释转换到 @c T 。 */
	template <typename T>
	struct ReinterpretCast
	{
		/**
		 * @brief 执行 @c reinterpret_cast<T> 。
		 * @tparam V 源类型
		 * @param[in] v 待转换值
		 * @return 转换结果
		 */
		template <typename V>
		constexpr decltype(auto) operator()(V &&v) const
		{
			return reinterpret_cast<T>(v);
		}
	};

	/** @brief C 风格转换到 @c T 。 */
	template <typename T>
	struct CStyleCast
	{
		/**
		 * @brief 执行 C 风格转换到 @c T 。
		 * @tparam V 源类型
		 * @param[in] v 待转换值
		 * @return 转换结果
		 */
		template <typename V>
		constexpr decltype(auto) operator()(V &&v) const
		{
			return (T)v;
		}
	};
#pragma endregion Special

	/** @brief 判断整数是否为偶数。 */
	struct IsEven
	{
		/**
		 * @brief 判断是否为偶数。
		 * @tparam T 整数类型
		 * @param[in] v 待测值
		 * @return 偶数为 @c true
		 */
		template <typename T>
		constexpr decltype(auto) operator()(T &&v) const
		{
			return (v & 1) == 0;
		}
	};

	/** @brief 判断整数是否为奇数。 */
	struct IsOdd
	{
		/**
		 * @brief 判断是否为奇数。
		 * @tparam T 整数类型
		 * @param[in] v 待测值
		 * @return 奇数为 @c true
		 */
		template <typename T>
		constexpr decltype(auto) operator()(T &&v) const
		{
			return (v & 1) == 1;
		}
	};

	/** @brief 无参返回常量 @c Val 的可调用对象。 */
	template <typename T>
	struct Constant
	{
		/** @brief 持有的常量值。 */
		T Val;

		/**
		 * @brief 以 @p v 初始化常量。
		 * @param[in] v 常量值
		 */
		Constant(T &&v) : Val(v)
		{
		}

		/**
		 * @brief 返回 @c Val 。
		 * @return 常量值
		 */
		constexpr decltype(auto) operator()() const
		{
			return Val;
		}
	};

	/** @brief 按值转发（拷贝）参数。 */
	struct Forward
	{
		/**
		 * @brief 按值返回参数。
		 * @tparam T 值类型
		 * @param[in] v 输入值
		 * @return 拷贝后的 @p v
		 */
		template <typename T>
		constexpr decltype(auto) operator()(T v) const
		{
			return v;
		}
	};

	/** @brief 继承多可调用体的 @c std::visit 辅助类型。 */
	template <typename... T>
	struct Visitor : T...
	{
		/** @brief 继承各基类的 @c operator() 重载。 */
		using T::operator()...;
	};
	/**
	 * @brief 由一组可调用对象推导 @c Visitor 类型。
	 * @tparam Ts 可调用对象类型
	 */
	template <typename... Ts>
	Visitor(Ts...) -> Visitor<Ts...>;

	template <typename Fn>
	struct FunctionHelper;

#define CuFunc__HelperBody                                                             \
	{                                                                                  \
		using Result = TR;                                                             \
		static constexpr auto ArgsN = sizeof...(TArgs);                                \
		template <std::size_t Idx>                                                     \
		struct Arg                                                                     \
		{                                                                              \
			using Type = typename std::tuple_element<Idx, std::tuple<TArgs...>>::type; \
		};                                                                             \
	}

	/** @brief 萃取函数类型 @c TR(TArgs...) 的返回类型与参数元信息。 */
	template <typename TR, typename... TArgs>
	struct FunctionHelper<TR(TArgs...)> CuFunc__HelperBody;

	/** @brief 萃取 @c std::function<TR(TArgs...)> 的签名元信息。 */
	template <typename TR, typename... TArgs>
	struct FunctionHelper<std::function<TR(TArgs...)>> CuFunc__HelperBody;

	/** @brief 萃取成员函数指针 @c TR(Fn::*)(TArgs...) 的签名元信息。 */
	template <typename Fn, typename TR, typename... TArgs>
	struct FunctionHelper<TR (Fn::*)(TArgs...)> CuFunc__HelperBody;

#define CuFunc__MakeConditional(name, tf, ff)                                        \
	template <typename CondFn, typename TrueFn, typename FalseFn>            \
	struct Conditional##name                                                 \
	{                                                                        \
		CondFn CondFunc;                                                     \
		TrueFn TrueFunc;                                                     \
		FalseFn FalseFunc;                                                   \
		Conditional##name(CondFn &&cond, TrueFn &&trueFn, FalseFn &&falseFn) \
			: CondFunc(cond), TrueFunc(trueFn), FalseFunc(falseFn)           \
		{                                                                    \
		}                                                                    \
		template <typename T>                                                \
		/** @brief 按条件选择分支并调用。                                      \
		 *  @tparam T 输入类型                                            \
		 *  @param[in] v 输入值                                            \
		 *  @return 选中分支的调用结果 */                                    \
		constexpr decltype(auto) operator()(T &&v) const                     \
		{                                                                    \
			return CondFunc(v) ? TrueFunc(tf) : FalseFunc(ff);               \
		}                                                                    \
	}

	CuFunc__MakeConditional(_0_0, , );
	CuFunc__MakeConditional(_1_1, v, v);
	CuFunc__MakeConditional(_1_0, v, );
	CuFunc__MakeConditional(_0_1, , v);

	/** @brief 不可变风格的序列容器封装（底层 @c std::vector ）。 */
	template <typename T>
	struct Array
	{
		/** @brief 元素类型。 */
		using ValueType = T;

		/** @brief 底层存储（函数式 API 多返回新 @c Array ，原地修改仅限 @c SetInPlace 等）。 */
		std::vector<ValueType> Data{};

		/** @brief 空序列。 */
		Array() = default;

		/** @brief 由初始化列表构造。 @param[in] list 元素列表 */
		Array(std::initializer_list<ValueType> list) : Data(list)
		{
		}

		/** @brief 接管 @c vector 。 @param[in] cont 源向量（移动） */
		explicit Array(std::vector<T> cont) : Data(std::move(cont))
		{
		}

		/**
		 * @brief 从 @c std::array 拷贝构造。
		 * @tparam Size 数组长度
		 * @param[in] cont 源数组
		 */
		template <std::size_t Size>
		explicit Array(std::array<T, Size> cont)
		{
			std::copy(cont.begin(), cont.end(), std::back_inserter(Data));
		}

		/**
		 * @brief 拷贝迭代器区间。
		 * @tparam It 输入迭代器
		 * @param[in] begin 区间起始
		 * @param[in] end 区间末尾
		 */
		template <typename It>
		Array(It begin, It end)
		{
			std::copy(begin, end, std::back_inserter(Data));
		}

		/**
		 * @brief 拷贝为指定容器类型。
		 * @tparam Cont 目标容器
		 * @return 含本序列元素的新容器
		 */
		template <typename Cont>
		[[nodiscard]] Cont To() const
		{
			Cont buf{};
			std::copy_n(Data.begin(), Data.size(), std::back_inserter(buf));
			return buf;
		}

		/** @brief 转为 @c vector 。 @return 副本向量 */
		[[nodiscard]] std::vector<ValueType> ToVector() const
		{
			return To<std::vector<ValueType>>();
		}

		/** @brief 转为定长 @c array 。 @tparam Size 长度 @return 新数组 */
		template <std::size_t Size>
		[[nodiscard]] std::array<ValueType, Size> ToArray() const
		{
			std::array<ValueType, Size> buf;
			std::copy_n(Data.begin(), std::min(Size, Data.size()), buf.begin());
			return buf;
		}

		/** @brief 隐式转为 @c vector 。 @return 元素副本 */
		operator std::vector<ValueType>()
		{
			return ToVector();
		}

		/** @brief 拼接另一序列。
		 * @param[in] val 待追加序列
		 * @return 拼接后的新 @c Array */
		[[nodiscard]] decltype(auto) Append(const Array<ValueType> &val) const
		{
			Array<ValueType> buf(Data);
			buf.Data.insert(buf.Data.end(), val.Data.begin(), val.Data.end());
			return buf;
		}

		/** @brief 算术平均值。
		 * @return 平均值
		 * @throws DataException 空序列 */
		[[nodiscard]] decltype(auto) Average() const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return Sum() / static_cast<ValueType>(Data.size());
		}

		/** @brief 先映射再求平均。
		 * @tparam Func 映射函数
		 * @param[in] fn 映射函数
		 * @return 投影后的平均值 */
		template <typename Func>
		[[nodiscard]] decltype(auto) AverageBy(Func &&fn) const
		{
			return Map(fn).Average();
		}

		/** @brief 拷贝子序列到目标指定位置。
		 * @tparam Cont 目标 @c Array 类型
		 * @param[in] srcIdx 源起始索引
		 * @param[in] destArr 目标序列
		 * @param[in] destIdx 目标起始索引
		 * @param[in] count 元素个数
		 * @return 更新后的目标副本
		 * @throws DataException 越界 */
		template <typename Cont>
		[[nodiscard]] decltype(auto) Blit(const std::size_t srcIdx, const Cont &destArr, const std::size_t destIdx,
										  const std::size_t count)
		{
			const std::size_t n1 = std::distance(Data.begin() + srcIdx, Data.end());
			const std::size_t n2 = std::distance(destArr.Data.begin() + destIdx, destArr.Data.end());
			if (n1 < count || n2 < count)
				throw CuFunc__OutOfRangeException;
			Array buf(destArr.Data);
			std::copy_n(Data.begin() + srcIdx, count, buf.Data.begin() + destIdx);
			return buf;
		}

		/** @brief 映射为 optional 并丢弃无值项。
		 * @tparam Func 映射函数
		 * @param[in] fn 映射函数
		 * @return 扁平化后的非空值序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) Choose(Func &&fn) const
		{
			return Map(fn).Filter([](const auto &x)
								  { return x.has_value(); })
				.Map([](const auto &x)
					 { return x.value(); });
		}

		/** @brief 映射后展平一层。
		 * @tparam Func 映射函数
		 * @param[in] fn 映射函数
		 * @return 展平后的序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) Collect(Func &&fn) const
		{
			return Map(fn).Concat();
		}

		/** @brief 将嵌套 @c Array 级联拼接。
		 * @return 拼接结果 */
		[[nodiscard]] decltype(auto) Concat() const
		{
			return Reduce([](const auto &s, const auto &v)
						  { return s.Append(v); });
		}

		/** @brief 统计各值出现次数。
		 * @return 按频次降序的 @c (值,次数) 列表 */
		[[nodiscard]] decltype(auto) Count() const
		{
			std::unordered_map<ValueType, uint64_t> buf;
			for (const auto &i : Data)
			{
				if (auto p = buf.find(i); p != buf.end())
				{
					++p->second;
					continue;
				}
				buf.emplace(i, 1);
			}
			Array<std::pair<ValueType, uint64_t>> res;
			for (const auto &it : buf)
				res.Data.push_back(it);
			std::sort(res.Data.begin(), res.Data.end(),
					  [](const auto &a, const auto &b)
					  { return std::greater<>()(a.second, b.second); });
			return res;
		}

		/** @brief 按投影键统计频次。
		 * @tparam Func 键函数
		 * @param[in] fn 键函数
		 * @return 频次统计结果 */
		template <typename Func>
		[[nodiscard]] decltype(auto) CountBy(Func &&fn) const
		{
			return Map(fn).Count();
		}

		/** @brief 创建定长默认填充序列。
		 * @param[in] count 长度
		 * @return 新序列 */
		static decltype(auto) Create(const std::size_t &count)
		{
			return Array(std::vector(count, ValueType{}));
		}

		/** @brief 创建定长并填充。
		 * @param[in] count 长度
		 * @param[in] val 填充值
		 * @return 新序列 */
		static decltype(auto) Create(const std::size_t &count, const ValueType &val)
		{
			return Array(std::vector(count, val));
		}

		/** @brief 保序去重。
		 * @return 去重后的序列 */
		[[nodiscard]] decltype(auto) Distinct() const
		{
			Array<ValueType> buf;
			std::unordered_set<ValueType> cache;
			for (const auto &i : Data)
			{
				if (cache.find(i) != cache.end())
					continue;
				buf.Data.emplace_back(i);
				cache.emplace(i);
			}
			return buf;
		}

		/** @brief 按键去重。
		 * @tparam Func 键函数
		 * @param[in] fn 键函数
		 * @return 去重后的序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) DistinctBy(Func &&fn) const
		{
			Array<ValueType> buf;
			std::unordered_set<decltype(fn(std::declval<const ValueType &>()))> cache;
			for (const auto &i : Data)
			{
				const auto v = fn(i);
				if (cache.find(v) != cache.end())
					continue;
				buf.Data.emplace_back(i);
				cache.emplace(v);
			}
			return buf;
		}

		/** @brief 是否为空。
		 * @return 无元素为 @c true */
		[[nodiscard]] bool Empty() const
		{
			return Data.empty();
		}

		/** @brief 恰有一个元素时返回它。
		 * @return 唯一元素
		 * @throws DataException 元素个数不为 1 */
		[[nodiscard]] decltype(auto) ExactlyOne() const
		{
			if (Length() != 1)
				throw CuFunc__OneElementException;
			return Data[0];
		}

		/** @brief 是否存在满足谓词的元素。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 存在为 @c true */
		template <typename Func>
		[[nodiscard]] bool Exists(Func &&fn) const
		{
			return std::find_if(Data.begin(), Data.end(), fn) != Data.end();
		}

		/**
		 * @brief 多序列 zip 后判断是否存在满足谓词的元素。
		 * @tparam Func 谓词类型
		 * @tparam Arrays 附加序列类型
		 * @param[in] fn 谓词（接收各序列同位元素）
		 * @param[in] arrays 参与 zip 的其它序列
		 * @return 存在为 @c true
		 */
		template <typename Func, typename... Arrays>
		[[nodiscard]] bool Exists(Func &&fn, Arrays &&...arrays) const
		{
			const auto n = std::min({Length(), MapLength(arrays)...});
			for (std::size_t i = 0; i < n; ++i)
			{
				if (fn(Nth(i), MapNth(i, arrays)...))
					return true;
			}
			return false;
		}

		/** @brief 在拷贝上填充区间。
		 * @param[in] start 起始索引
		 * @param[in] count 长度
		 * @param[in] val 填充值
		 * @return 填充后的新序列 */
		[[nodiscard]] decltype(auto) Fill(const std::size_t start, const std::size_t count, const ValueType &val)
		{
			Array buf(Data);
			std::fill_n(buf.Data.begin() + start, count, val);
			return buf;
		}

		/** @brief 过滤保留谓词为真的元素。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 过滤后的序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) Filter(Func &&fn) const
		{
			Array<ValueType> buf;
			std::copy_if(Data.begin(), Data.end(), std::back_inserter(buf.Data), fn);
			return buf;
		}

		/** @brief 首个满足谓词的元素。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 匹配元素
		 * @throws DataException 未找到或空序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) Find(Func &&fn) const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			const auto pos = std::find_if(Data.begin(), Data.end(), fn);
			if (pos == Data.end())
				throw CuFunc__NotFoundException;
			return *pos;
		}

		/** @brief 首个满足谓词的索引。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 索引
		 * @throws DataException 未找到或空序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) FindIndex(Func &&fn) const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			const auto pos = std::find_if(Data.begin(), Data.end(), fn);
			if (pos == Data.end())
				throw CuFunc__NotFoundException;
			return std::distance(Data.begin(), pos);
		}

		/** @brief 左折叠。
		 * @tparam Func 累加器
		 * @tparam Val 初值类型
		 * @param[in] fn 二元函数
		 * @param[in] init 初值
		 * @return 折叠结果 */
		template <typename Func, typename Val>
		[[nodiscard]] decltype(auto) Fold(Func &&fn, const Val &init) const
		{
			return std::reduce(Data.begin(), Data.end(), init, fn);
		}

		/**
		 * @brief 多序列 zip 左折叠（按最短长度）。
		 * @tparam Func 累加器
		 * @tparam Val 初值类型
		 * @tparam Args 附加序列类型
		 * @param[in] fn 累加函数
		 * @param[in] init 初值
		 * @param[in] args 附加序列
		 * @return 折叠结果
		 */
		template <typename Func, typename Val, typename... Args>
		[[nodiscard]] decltype(auto) Fold(Func &&fn, const Val &init, Args &&...args) const
		{
			auto st = init;
			const auto n = std::min({Length(), MapLength(args)...});
			for (std::size_t i = 0; i < n; ++i)
				st = fn(st, Nth(i), MapNth(i, args)...);
			return st;
		}

		/** @brief 右折叠。
		 * @tparam Func 累加器
		 * @tparam Val 初值类型
		 * @param[in] fn 二元函数
		 * @param[in] init 初值
		 * @return 折叠结果 */
		template <typename Func, typename Val>
		[[nodiscard]] decltype(auto) FoldBack(Func &&fn, const Val &init) const
		{
			return Rev().Fold(fn, init);
		}

		/**
		 * @brief 多序列 zip 右折叠（按最短长度）。
		 * @tparam Func 累加器
		 * @tparam Val 初值类型
		 * @tparam Args 附加序列类型
		 * @param[in] fn 累加函数
		 * @param[in] init 初值
		 * @param[in] args 附加序列
		 * @return 折叠结果
		 */
		template <typename Func, typename Val, typename... Args>
		[[nodiscard]] decltype(auto) FoldBack(Func &&fn, const Val &init, Args &&...args) const
		{
			auto st = init;
			const auto n = std::min({Length(), MapLength(args)...});
			for (std::size_t i = n; i > 0; --i)
				st = fn(st, Nth(i - 1), MapNth(i - 1, args)...);
			return st;
		}

		/** @brief 是否全部满足谓词。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 全部为真时 @c true */
		template <typename Func>
		[[nodiscard]] decltype(auto) ForAll(Func &&fn) const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return std::all_of(Data.begin(), Data.end(), fn);
		}

		/**
		 * @brief 多序列 zip 后判断是否全部满足谓词。
		 * @tparam Func 谓词类型
		 * @tparam Arrays 附加序列类型
		 * @param[in] fn 谓词
		 * @param[in] arrays 参与 zip 的其它序列
		 * @return 全部为真时 @c true
		 */
		template <typename Func, typename... Arrays>
		[[nodiscard]] decltype(auto) ForAll(Func &&fn, Arrays &&...arrays) const
		{
			const auto n = std::min({Length(), MapLength(arrays)...});
			for (std::size_t i = 0; i < n; ++i)
			{
				if (!fn(Nth(i), MapNth(i, arrays)...))
					return false;
			}
			return true;
		}

		/** @brief 按键分组。
		 * @tparam Func 键函数
		 * @param[in] fn 键函数
		 * @return 键到子序列的列表 */
		template <typename Func>
		[[nodiscard]] decltype(auto) GroupBy(Func &&fn) const
		{
			using K = decltype(fn(std::declval<const ValueType &>()));
			using V = Array<ValueType>;
			std::unordered_map<K, V> buf;
			for (std::size_t i = 0; i < Length(); ++i)
			{
				const auto val = Nth(i);
				const auto key = fn(val);
				if (const auto it = buf.find(key); it != buf.end())
				{
					it->second.Data.emplace_back(val);
					continue;
				}
				buf.emplace(key, Create(1, val));
			}
			Array<std::pair<K, V>> res;
			for (const auto &x : buf)
				res.Data.push_back(x);
			return res;
		}

		/** @brief 首元素。
		 * @return 第一个元素
		 * @throws DataException 空序列 */
		[[nodiscard]] decltype(auto) Head() const
		{
			if (Empty())
				throw CuFunc__OneElementException;
			return Data[0];
		}

		/** @brief 首元素与余下序列。
		 * @return @c pair<首元素, 余下Array> */
		[[nodiscard]] decltype(auto) HeadTail() const
		{
			if (Empty())
				throw CuFunc__OneElementException;
			return std::make_pair(Head(), Skip(1));
		}

		/** @brief 按索引生成序列。
		 * @param[in] n 长度
		 * @param[in] fn 索引到元素的函数
		 * @return 生成的序列 */
		static decltype(auto) Init(std::size_t n, const std::function<ValueType(std::size_t)> &fn)
		{
			auto buf = Create(n, ValueType{});
			std::generate_n(buf.Data.begin(), n, [&, i = static_cast<std::size_t>(0)]() mutable
							{ return fn(i++); });
			return buf;
		}

		/**
		 * @brief 对每个元素执行副作用。
		 * @tparam Func 回调类型
		 * @param[in] fn 回调函数
		 */
		template <typename Func>
		void Iter(Func &&fn) const
		{
			std::for_each(Data.begin(), Data.end(), fn);
		}

		/**
		 * @brief 多序列 zip 后对每行元素执行回调。
		 * @tparam Func 回调类型
		 * @tparam Arrays 附加序列类型
		 * @param[in] fn 回调函数
		 * @param[in] arrays 附加序列
		 */
		template <typename Func, typename... Arrays>
		void Iter(Func &&fn, Arrays &&...arrays) const
		{
			const auto n = std::min({Length(), MapLength(arrays)...});
			for (std::size_t i = 0; i < n; ++i)
				fn(Nth(i), MapNth(i, arrays)...);
		}

		/**
		 * @brief 带索引遍历每个元素。
		 * @tparam Func 回调类型
		 * @param[in] fn @c (index, element) 回调
		 */
		template <typename Func>
		void Iteri(Func &&fn) const
		{
			std::for_each(Data.begin(), Data.end(),
						  [&, i = static_cast<std::size_t>(0)](const auto &it) mutable
						  { fn(i++, it); });
		}

		/**
		 * @brief 带索引的多序列 zip 遍历。
		 * @tparam Func 回调类型
		 * @tparam Arrays 附加序列类型
		 * @param[in] fn @c (index, ...) 回调
		 * @param[in] arrays 附加序列
		 */
		template <typename Func, typename... Arrays>
		void Iteri(Func &&fn, Arrays &&...arrays) const
		{
			const auto n = std::min({Length(), MapLength(arrays)...});
			std::for_each_n(Data.begin(), n, [&, i = static_cast<std::size_t>(0)](const auto &it) mutable
							{
            fn(i, it, MapNth(i, arrays)...);
            ++i; });
		}

		/** @brief 末元素。
		 * @return 最后一个元素
		 * @throws DataException 空序列 */
		[[nodiscard]] decltype(auto) Last()
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return *Data.rbegin();
		}

		/** @brief 元素个数。
		 * @return 长度 */
		[[nodiscard]] decltype(auto) Length() const
		{
			return Data.size();
		}

		/** @brief 映射变换。
		 * @tparam Func 映射函数
		 * @param[in] fn 映射函数
		 * @return 映射后的 @c Array */
		template <typename Func>
		[[nodiscard]] decltype(auto) Map(Func &&fn) const
		{
			Array<decltype(fn(std::declval<const ValueType &>()))> buf;
			std::transform(Data.begin(), Data.end(), std::back_inserter(buf.Data), fn);
			return buf;
		}

		/**
		 * @brief 多序列 zip 后映射为新型 @c Array 。
		 * @tparam Func 映射函数
		 * @tparam Arrays 附加序列类型
		 * @param[in] fn 映射函数
		 * @param[in] arrays 附加序列
		 * @return 映射后的序列
		 */
		template <typename Func, typename... Arrays>
		[[nodiscard]] decltype(auto) Map(Func &&fn, Arrays &&...arrays) const
		{
			Array<decltype(fn(std::declval<const ValueType &>(), MapNth(0, arrays)...))> buf;
			const auto n = std::min({Length(), MapLength(arrays)...});
			for (std::size_t i = 0; i < n; ++i)
				buf.Data.emplace_back(fn(Nth(i), MapNth(i, arrays)...));
			return buf;
		}

		/** @brief 带索引映射。
		 * @tparam Func 映射函数
		 * @param[in] fn @c (index, element) 映射
		 * @return 映射后的 @c Array */
		template <typename Func>
		[[nodiscard]] decltype(auto) Mapi(Func &&fn) const
		{
			Array<decltype(fn(std::size_t{}, std::declval<const ValueType &>()))> buf;
			std::transform(Data.begin(), Data.end(), std::back_inserter(buf.Data),
						   [&, i = static_cast<std::size_t>(0)](const auto &it) mutable
						   { return fn(i++, it); });
			return buf;
		}

		/**
		 * @brief 带索引的多序列 zip 映射。
		 * @tparam Func 映射函数
		 * @tparam Arrays 附加序列类型
		 * @param[in] fn @c (index, ...) 映射函数
		 * @param[in] arrays 附加序列
		 * @return 映射后的序列
		 */
		template <typename Func, typename... Arrays>
		[[nodiscard]] decltype(auto) Mapi(Func &&fn, Arrays &&...arrays) const
		{
			Array<decltype(fn(std::size_t{}, std::declval<const ValueType &>(), MapNth(0, arrays)...))> buf;
			const auto n = std::min({Length(), MapLength(arrays)...});
			for (std::size_t i = 0; i < n; ++i)
				buf.Data.emplace_back(fn(i, Nth(i), MapNth(i, arrays)...));
			return buf;
		}

		/** @brief 最大元素。
		 * @return 最大者
		 * @throws DataException 空序列 */
		[[nodiscard]] decltype(auto) Max() const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return *std::max_element(Data.begin(), Data.end());
		}

		/** @brief 按投影取最大原元素。
		 * @tparam Func 投影函数
		 * @param[in] fn 投影函数
		 * @return 对应原元素 */
		template <typename Func>
		[[nodiscard]] decltype(auto) MaxBy(Func &&fn) const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return *std::max_element(Data.begin(), Data.end(),
									 [&](const auto &a, const auto &b)
									 { return std::less<>{}(fn(a), fn(b)); });
		}

		/** @brief 最小元素。
		 * @return 最小者
		 * @throws DataException 空序列 */
		[[nodiscard]] decltype(auto) Min() const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return *std::min_element(Data.begin(), Data.end());
		}

		/** @brief 按投影取最小原元素。
		 * @tparam Func 投影函数
		 * @param[in] fn 投影函数
		 * @return 对应原元素 */
		template <typename Func>
		[[nodiscard]] decltype(auto) MinBy(Func &&fn) const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return *std::min_element(Data.begin(), Data.end(),
									 [&](const auto &a, const auto &b)
									 { return std::less<>()(fn(a), fn(b)); });
		}

		/** @brief 按索引访问。
		 * @param[in] index 下标
		 * @return 元素引用
		 * @throws std::out_of_range 越界 */
		[[nodiscard]] decltype(auto) Nth(const std::size_t &index) const
		{
			return Data.at(index);
		}

		/** @brief 相邻元素对。
		 * @return @c pair 序列 */
		[[nodiscard]] decltype(auto) Pairwise() const
		{
			Array<std::pair<ValueType, ValueType>> buf;
			if (Length() < 2)
				return buf;
			for (std::size_t i = 1; i < Length(); ++i)
			{
				buf.Data.emplace_back(Nth(i - 1), Nth(i));
			}
			return buf;
		}

		/** @brief 按谓词拆分两组。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 满足/不满足两组 */
		template <typename Func>
		[[nodiscard]] decltype(auto) Partition(Func &&fn)
		{
			std::pair<Array<ValueType>, Array<ValueType>> buf;
			std::partition_copy(Data.begin(), Data.end(), std::back_inserter(buf.first.Data),
								std::back_inserter(buf.second.Data), fn);
			return buf;
		}

		/** @brief 按置换函数重排。
		 * @tparam Func 索引置换
		 * @param[in] fn 目标位置函数
		 * @return 重排后的序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) Permute(Func &&fn)
		{
			auto buf = Array<std::optional<ValueType>>::Create(Length());
			for (std::size_t i = 0; i < Length(); ++i)
			{
				const auto p = fn(i);
				if (buf.Nth(p).has_value())
					throw CuFunc__Ex(DataException, "the function did not compute a permutation");
				buf.Data[p] = Data[i];
			}
			return buf.Map([](const auto &x)
						   { return x.value(); });
		}

		/** @brief 首个返回 engaged optional 的映射值。
		 * @tparam Func 映射函数
		 * @param[in] fn 映射函数
		 * @return 提取的值
		 * @throws DataException 未找到 */
		template <typename Func>
		[[nodiscard]] decltype(auto) Pick(Func &&fn) const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			for (const auto &it : Data)
			{
				if (const auto val = fn(it); val.has_value())
					return (decltype(fn(Data[0])))val.value();
			}
			throw CuFunc__NotFoundException;
		}

		/** @brief 生成区间或等差序列。
		 * @param[in] begin 起始（或仅终点的上界）
		 * @param[in] end 终界或步长相关参数
		 * @return 新序列 */
		static decltype(auto) Range(const ValueType &begin, const ValueType &end)
		{
			auto buf = Array::Create(end - begin, begin);
			std::iota(buf.Data.begin(), buf.Data.end(), begin);
			return buf;
		}

		/**
		 * @brief 生成等差序列。
		 * @param[in] init 首项
		 * @param[in] count 项数
		 * @param[in] step 公差
		 * @return 新序列
		 */
		static decltype(auto) Range(const ValueType &init, const std::size_t &count, const ValueType &step)
		{
			Array<ValueType> buf;
			std::generate_n(std::back_inserter(buf.Data), count, [&, i = init]() mutable
							{
            const auto v = i;
            i += step;
            return v; });
			return buf;
		}

		/**
		 * @brief 生成 @c [0, end) 整数区间。
		 * @param[in] end 上界（不含）
		 * @return 新序列
		 */
		static decltype(auto) Range(const ValueType &end)
		{
			return Range(0, end);
		}

		/** @brief 二元归约。
		 * @tparam Func 二元函数
		 * @param[in] fn 归约函数
		 * @return 归约结果
		 * @throws DataException 空序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) Reduce(Func &&fn) const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return std::reduce(Data.begin() + 1, Data.end(), *Data.begin(), fn);
		}

		/** @brief 自尾部归约。
		 * @tparam Func 二元函数
		 * @param[in] fn 归约函数
		 * @return 归约结果 */
		template <typename Func>
		[[nodiscard]] decltype(auto) ReduceBack(Func &&fn) const
		{
			if (Empty())
				throw CuFunc__EmptySeqException;
			return std::reduce(Data.rbegin() + 1, Data.rend(), *Data.rbegin(), fn);
		}

		/** @brief 反序副本。
		 * @return 反序后的新序列 */
		[[nodiscard]] decltype(auto) Rev() const
		{
			Array<ValueType> buf;
			std::copy(Data.rbegin(), Data.rend(), std::back_inserter(buf.Data));
			return buf;
		}

		/** @brief 前缀折叠。
		 * @tparam Func 二元函数
		 * @tparam Val 初值类型
		 * @param[in] fn 累加函数
		 * @param[in] init 初始累积值
		 * @return 含中间结果的序列 */
		template <typename Func, typename Val>
		[[nodiscard]] decltype(auto) Scan(Func &&fn, const Val &init) const
		{
			Array<Val> buf;
			buf.Data.push_back(init);
			std::for_each(Data.begin(), Data.end(), [&](const auto &it)
						  { buf.Data.push_back(fn(buf.Last(), it)); });
			return buf;
		}

		/** @brief 后缀折叠。
		 * @tparam Func 二元函数
		 * @tparam Val 初值类型
		 * @param[in] fn 累加函数
		 * @param[in] init 初始累积值
		 * @return 含中间结果的序列 */
		template <typename Func, typename Val>
		[[nodiscard]] decltype(auto) ScanBack(Func &&fn, const Val &init) const
		{
			Array<Val> buf;
			buf.Data.push_back(init);
			std::for_each(Data.rbegin(), Data.rend(),
						  [&](const auto &it)
						  { buf.Data.insert(buf.Data.begin(), fn(buf.Head(), it)); });
			return buf;
		}

		/** @brief 不可变地在索引处写入。
		 * @param[in] idx 索引
		 * @param[in] val 新值
		 * @return 更新后的副本 */
		[[nodiscard]] decltype(auto) Set(const std::size_t idx, const ValueType &val) const
		{
			Array buf(Data);
			buf.Data.at(idx) = val;
			return buf;
		}

		/** @brief 原地写入索引处。
		 * @param[in] idx 索引
		 * @param[in] val 新值
		 * @return @c *this */
		[[nodiscard]] decltype(auto) SetInPlace(const std::size_t idx, const ValueType &val)
		{
			Data.at(idx) = val;
			return *this;
		}

		template <typename Val>
		/** @brief 单元素序列。
		 * @tparam Val 元素类型
		 * @param[in] init 元素值
		 * @return 长度为 1 的序列 */
		static decltype(auto) Singleton(const Val &init)
		{
			return Array::Create(1, init);
		}

		/** @brief 跳过前若干元素。
		 * @param[in] count 跳过个数
		 * @return 余下序列 */
		[[nodiscard]] decltype(auto) Skip(const std::size_t &count) const
		{
			if (count > Length())
				throw CuFunc__OutOfRangeException;
			Array<ValueType> buf;
			std::copy(Data.begin() + count, Data.end(), std::back_inserter(buf.Data));
			return buf;
		}

		/** @brief 跳过首部满足谓词的前缀。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 余下序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) SkipWhile(Func &&fn) const
		{
			Array<ValueType> buf;
			const auto pos = std::find_if_not(Data.begin(), Data.end(), fn);
			std::copy(pos, Data.end(), std::back_inserter(buf.Data));
			return buf;
		}

		/** @brief 升序排序副本。
		 * @return 排序后的新序列 */
		[[nodiscard]] decltype(auto) Sort() const
		{
			Array buf(Data);
			std::sort(buf.Data.begin(), buf.Data.end());
			return buf;
		}

		/** @brief 按键排序副本。
		 * @tparam Func 键函数
		 * @param[in] fn 键函数
		 * @return 排序后的新序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) SortBy(Func &&fn) const
		{
			Array buf(Data);
			std::sort(buf.Data.begin(), buf.Data.end(),
					  [&](const auto &a, const auto &b)
					  { return std::less<>()(fn(a), fn(b)); });
			return buf;
		}

		/** @brief 自定义比较排序副本。
		 * @tparam Func 比较函数
		 * @param[in] fn 比较函数
		 * @return 排序后的新序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) SortWith(Func &&fn) const
		{
			Array buf(Data);
			std::sort(buf.Data.begin(), buf.Data.end(), fn);
			return buf;
		}

		/** @brief 原地升序排序。
		 * @return @c *this */
		[[nodiscard]] decltype(auto) SortInPlace()
		{
			std::sort(Data.begin(), Data.end());
			return *this;
		}

		/** @brief 原地按键排序。
		 * @tparam Func 键函数
		 * @param[in] fn 键函数
		 * @return @c *this */
		template <typename Func>
		[[nodiscard]] decltype(auto) SortByInPlace(Func &&fn)
		{
			std::sort(Data.begin(), Data.end(), [&](const auto &a, const auto &b)
					  { return std::less<>()(fn(a), fn(b)); });
			return *this;
		}

		/** @brief 原地自定义比较排序。
		 * @tparam Func 比较函数
		 * @param[in] fn 比较函数
		 * @return @c *this */
		template <typename Func>
		[[nodiscard]] decltype(auto) SortWithInPlace(Func &&fn)
		{
			std::sort(Data.begin(), Data.end(), fn);
			return *this;
		}

		/** @brief 取子区间。
		 * @param[in] start 起始索引
		 * @param[in] size 长度
		 * @return 子序列 */
		[[nodiscard]] decltype(auto) Sub(const std::size_t start, const std::size_t size) const
		{

			if (start + size > Length())
				throw CuFunc__OutOfRangeException;
			Array<ValueType> buf;
			std::copy_n(Data.begin() + start, size, std::back_inserter(buf.Data));
			return buf;
		}

		/** @brief 元素求和。
		 * @return 总和 */
		[[nodiscard]] decltype(auto) Sum() const
		{
			return std::reduce(Data.begin(), Data.end());
		}

		/** @brief 映射后求和。
		 * @tparam Func 映射函数
		 * @param[in] fn 映射函数
		 * @return 总和 */
		template <typename Func>
		[[nodiscard]] decltype(auto) SumBy(Func &&fn) const
		{
			return Map(fn).Sum();
		}

		/** @brief 取前若干元素。
		 * @param[in] count 个数
		 * @return 前缀序列 */
		[[nodiscard]] decltype(auto) Take(const std::size_t &count) const
		{
			if (count > Length())
				throw CuFunc__OutOfRangeException;
			Array<ValueType> buf;
			std::copy_n(Data.begin(), count, std::back_inserter(buf.Data));
			return buf;
		}

		/** @brief 取首部满足谓词的前缀。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 前缀序列 */
		template <typename Func>
		[[nodiscard]] decltype(auto) TakeWhile(Func &&fn) const
		{
			Array<ValueType> buf;
			const auto pos = std::find_if_not(Data.begin(), Data.end(), fn);
			std::copy(Data.begin(), pos, std::back_inserter(buf.Data));
			return buf;
		}

		/** @brief 除首元素外的序列。
		 * @return 余下序列 */
		[[nodiscard]] decltype(auto) Tail() const
		{
			if (Empty())
				throw CuFunc__OneElementException;
			Array<ValueType> buf;
			std::copy(Data.begin() + 1, Data.end(), std::back_inserter(buf.Data));
			return buf;
		}

		/** @brief optional 版 Find 。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 有值或空 */
		template <typename Func>
		[[nodiscard]] decltype(auto) TryFind(Func &&fn) const
		{
			using Type = std::optional<ValueType>;
			const auto pos = std::find_if(Data.begin(), Data.end(), fn);
			if (pos == Data.end())
				return Type{};
			const ValueType res = *pos;
			return Type(res);
		}

		/** @brief optional 版 FindIndex 。
		 * @tparam Func 谓词
		 * @param[in] fn 谓词
		 * @return 索引或空 */
		template <typename Func>
		[[nodiscard]] decltype(auto) TryFindIndex(Func &&fn) const
		{
			using Type = std::optional<decltype(std::distance(Data.begin(), Data.begin()))>;
			const auto pos = std::find_if(Data.begin(), Data.end(), fn);
			if (pos == Data.end())
				return Type{};
			return Type(std::distance(Data.begin(), pos));
		}

		/** @brief optional 版 Pick 。
		 * @tparam Func 映射函数
		 * @param[in] fn 映射函数
		 * @return 映射 optional 或空 */
		template <typename Func>
		[[nodiscard]] decltype(auto) TryPick(Func &&fn) const
		{
			using Type = std::optional<decltype(fn(std::declval<const ValueType &>()))>;
			for (const auto &it : Data)
			{
				if (const auto val = fn(it); val.has_value())
					return Type(val);
			}
			return Type{};
		}

		/** @brief 至多取 @p count 个元素。
		 * @param[in] count 上限
		 * @return 截断序列 */
		[[nodiscard]] decltype(auto) Truncate(const std::size_t &count) const
		{
			Array<ValueType> buf;
			std::copy_n(Data.begin(), std::min(count, Length()), std::back_inserter(buf.Data));
			return buf;
		}

		template <typename Func, typename Stat>
		/** @brief 由状态生成序列直至 @c nullopt 。
		 * @tparam Func 步进函数
		 * @tparam Stat 状态类型
		 * @param[in] fn 步进函数
		 * @param[in] status 初始状态
		 * @return 生成的序列 */
		static decltype(auto) Unfold(Func &&fn, Stat &&status)
		{
			Array<ValueType> buf;
			for (auto curSt = status;;)
			{
				auto tmp = fn(curSt);
				if (!tmp.has_value())
					break;
				auto [val, st] = *tmp;
				buf.Data.push_back(val);
				curSt = st;
			}
			return buf;
		}

		/** @brief 固定长度滑动窗口。
		 * @param[in] count 窗口大小
		 * @return 窗口序列的 @c Array */
		[[nodiscard]] decltype(auto) Windowed(const std::size_t &count) const
		{
			Array<Array<ValueType>> buf;
			if (Length() < count)
				return buf;
			for (int i = 0; i <= Length() - count; ++i)
			{
				Array<ValueType> tmp;
				std::copy_n(Data.begin() + i, count, std::back_inserter(tmp.Data));
				buf.Data.push_back(tmp);
			}
			return buf;
		}

		/** @brief 与另外若干序列 zip 为 tuple 。
		 * @tparam Args 其它 @c Array 类型
		 * @param[in] args 其它序列
		 * @return tuple 序列 */
		template <typename... Args>
		[[nodiscard]] decltype(auto) Zip(Args &&...args) const
		{
			Array<decltype(AsTuple(Nth(0), MapNth(0, args)...))> buf;
			const auto n = std::min({Length(), MapLength(args)...});
			for (std::size_t i = 0; i < n; ++i)
			{
				buf.Data.push_back(AsTuple(Nth(i), MapNth(i, args)...));
			}
			return buf;
		}

	private:
		template <typename... Args>
		[[nodiscard]] static decltype(auto) AsTuple(Args &&...args)
		{
			return std::forward_as_tuple(std::forward<Args>(args)...);
		}

		template <typename Arg>
		[[nodiscard]] static decltype(auto) MapNth(const std::size_t idx, Arg &&arg)
		{
			return arg.Nth(idx);
		}

		template <typename Arg>
		[[nodiscard]] static decltype(auto) MapLength(Arg &&arg)
		{
			return arg.Length();
		}
	};
} // namespace Func

#undef CuFunc__Ex

#undef CuFunc__EmptySeqException
#undef CuFunc__OneElementException
#undef CuFunc__NotFoundException
#undef CuFunc__OutOfRangeException
