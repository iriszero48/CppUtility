#pragma once

/**
 * @file Arguments.hpp
 * @brief 命令行参数解析（命名空间 @c CuArgs ）。
 */

#include <algorithm>
#include <any>
#include <charconv>
#include <filesystem>
#include <functional>
#include <optional>
#include <queue>
#include <sstream>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

#include "../Enum/Enum.hpp"
#include "../Utility/Utility.hpp"
#include "../String/String.hpp"
#include "../Exception/Except.hpp"
#include "../Ranges/Ranges.hpp"

/**
 * @namespace CuArgs
 * @brief 命令行选项注册、解析与取值。
 */
namespace CuArgs
{
    /** @brief 参数解析模块基础异常。 */
    CuExcept_MakeException(Exception, CuExcept, Exception);

    /** @brief 选项值转换或校验失败。 */
    CuExcept_MakeException(ConvertException, CuArgs, Exception);

    /** @brief 选项占用 argv 槽位数（0=开关，1=单值，>1=多值）。 */
    using ArgLengthType = int;

    /**
     * @brief 按选项占用的 argv 槽位数映射解析器写入的原始值类型。
     * @tparam Len @c ArgLength 模板参数（@c 0 / @c 1 / 其它表示多值）。
     */
    template <ArgLengthType Len>
    struct SetValueTypeImp
    {
        /** @brief @c Len>1 时为多个 @c string_view 。 */
        using Type = std::vector<std::string_view>;
    };

    /** @brief 单参选项：一个 @c string_view 。 */
    template <>
    struct SetValueTypeImp<1>
    {
        /** @brief 单值原始类型。 */
        using Type = std::string_view;
    };

    /** @brief 无参开关：仅 @c nullopt 占位。 */
    template <>
    struct SetValueTypeImp<0>
    {
        /** @brief 无参开关占位类型。 */
        using Type = std::nullopt_t;
    };

    /** @brief 命令行选项抽象接口。 */
        class IArgument
    {
    public:
        /** @brief 解析器传给 @c Set 的原始值联合体（按 @c GetArgLength 区分形态）。 */
        using SetValueType = std::variant<
            SetValueTypeImp<0>::Type,
            SetValueTypeImp<1>::Type,
            SetValueTypeImp<2>::Type>;

        /** @brief 除规范名外的别名集合。 */
                std::unordered_set<std::string> Alias{};

        /**
         * @brief 添加别名。
         * @param[in] alias 与规范名等价的 argv 令牌（不含前导 @c - ）。
         * @return @c *this ，便于链式调用。
         */
                IArgument &AddAlias(std::string alias)
        {
            Alias.emplace(std::move(alias));
            return *this;
        }

        /**
         * @brief 批量添加别名。
         * @tparam Args 可转为 @c std::string 的类型。
         * @param[in] aliases 别名列表。
         * @return @c *this 。
         */
        template <typename... Args>
        IArgument &AddAliases(Args &&...aliases)
        {
            (AddAlias(std::forward<Args>(aliases)), ...);
            return *this;
        }

        IArgument() = default;
        virtual ~IArgument() = default;
        /** @brief 拷贝构造。 */
        IArgument(const IArgument &) = default;
        /** @brief 移动构造。 */
        IArgument(IArgument &&) = default;
        /** @brief 拷贝赋值。 @return @c *this 。 */
        IArgument &operator=(const IArgument &) = default;
        /** @brief 移动赋值。 @return @c *this 。 */
        IArgument &operator=(IArgument &&) = default;

        /**
         * @brief 由解析器写入原始字符串值。
         * @param[in] value 与 @c GetArgLength 匹配的联合体形态。 
         */
        virtual void Set(const SetValueType &value) = 0;
        /** @brief 当前解析后的值（存于 @c std::any ）。 @return 类型依具体 @c Argument 而定。 */
        [[nodiscard]] virtual std::any Get() const = 0;
        /** @brief 规范选项名。 @return 注册时使用的名称字符串。 */
        [[nodiscard]] virtual std::string GetName() const = 0;
        /** @brief 选项说明文本。 @return 帮助列中的描述。 */
        [[nodiscard]] virtual std::string GetDesc() const = 0;
        /** @brief 该选项占用的 argv 值个数（不含开关名本身）。 @return @c 0 / @c 1 / 大于 @c 1 。 */
        [[nodiscard]] virtual ArgLengthType GetArgLength() const = 0;
        /** @brief 是否尚未写入有效值。 @return 未解析或开关未出现时为 @c true 。 */
        [[nodiscard]] virtual bool Empty() const = 0;
        /** @brief 是否为必填项。 @return 模板 @c Required 为 @c true 时恒为 @c true 。 */
        [[nodiscard]] virtual bool IsRequired() const = 0;
        /** @brief 当前值的字符串表示。 @return 用于 @c GetValuesDesc 的展示文本。 */
        [[nodiscard]] virtual std::string ToString() const = 0;
    };

    /** @brief 泛型选项，支持自定义转换/校验/字符串化。 */
        template <typename T = std::string, ArgLengthType ArgLength = 1, bool Required = false>
    class Argument : public IArgument
    {
    public:
        /** @brief 选项值类型。 */
        using ValueType = T;

        /** @brief 转换函数内联参数类型（与 @c ArgLength 对应）。 */
        using ConvertFuncParamInlineType = typename SetValueTypeImp<ArgLength>::Type;
        /** @brief 转换函数参数类型。 */
        using ConvertFuncParamType = const ConvertFuncParamInlineType &;
        /** @brief 原始字符串到 @c ValueType 的转换器。 */
        using ConvertFuncType = std::function<ValueType(ConvertFuncParamType)>;

        /** @brief 值到展示字符串的转换器。 */
        using ToStringFuncType = std::function<std::string(const ValueType &)>;

        /** @brief 写入前校验谓词类型。 */
        using ValidateFuncType = std::function<bool(const ValueType &)>;

        /** @brief 写入前校验；默认恒真。 */
                ValidateFuncType Validate = [](const auto&) { return true; };

        /**
         * @brief 构造带默认值的选项。
         * @param[in] name 规范名。
         * @param[in] desc 说明文本。
         * @param[in] defaultValue 未出现在 argv 时的初值。
         * @param[in] convert 原始串到值的转换，默认流提取。
         * @param[in] toString 值到字符串，默认流输出。
         */
        explicit Argument(std::string name,
                          std::string desc,
                          ValueType defaultValue,
                          ConvertFuncType convert = DefaultConvert,
                          ToStringFuncType toString = DefaultToString)
            : name_(std::move(name)), desc_(std::move(desc)), val_(std::move(defaultValue)), convert_(std::move(convert)),
              toString_(std::move(toString))
        {
        }

        /**
         * @brief 构造无初值选项（解析前为空）。
         * @param[in] name 规范名。
         * @param[in] desc 说明文本。
         * @param[in] convert 原始串到值的转换。
         * @param[in] toString 值到字符串。
         */
        explicit Argument(std::string name,
                          std::string desc,
                          ConvertFuncType convert = DefaultConvert,
                          ToStringFuncType toString = DefaultToString)
            : name_(std::move(name)), desc_(std::move(desc)), convert_(std::move(convert)), toString_(std::move(toString))
        {
        }

        /**
         * @brief 由解析器写入原始字符串值。
         * @param[in] value 与 @c GetArgLength 匹配的联合体形态。 
         */
        void Set(const SetValueType &value) override
        {
	        try
	        {
		        auto raw = convert_(std::get<ConvertFuncParamInlineType>(value));
		        if (!Validate(raw))
			        throw ConvertException("Validate failed");

		        val_ = std::move(raw);
	        }
	        catch (const std::exception& ex)
	        {
		        throw ConvertException("convert failed", CuExcept::GetExceptionName<ConvertException>{}(),
                    CuUtil_SourceCurrent, CuUtil::Stacktrace::Stacktrace::Current(), ex);
	        }
        }

        /** @brief 当前解析后的值（存于 @c std::any ）。 @return 类型依具体 @c Argument 而定。 */
        [[nodiscard]] std::any Get() const override
        {
            return val_;
        }

        /** @brief 规范选项名。 @return 注册时使用的名称字符串。 */
        [[nodiscard]] std::string GetName() const override
        {
            return name_;
        }

        /** @brief 选项说明文本。 @return 帮助列中的描述。 */
        [[nodiscard]] std::string GetDesc() const override
        {
            return desc_;
        }

        /** @brief 该选项占用的 argv 值个数（不含开关名本身）。 @return @c 0 / @c 1 / 大于 @c 1 。 */
        [[nodiscard]] ArgLengthType GetArgLength() const override
        {
            return ArgLength;
        }

        /** @brief 是否尚未写入有效值。 @return 未解析或开关未出现时为 @c true 。 */
        [[nodiscard]] bool Empty() const override
        {
            return !val_.has_value();
        }

        /** @brief 是否为必填项。 @return 模板 @c Required 为 @c true 时恒为 @c true 。 */
        [[nodiscard]] bool IsRequired() const override
        {
            return Required;
        }

        /** @brief 当前值的字符串表示。 @return 用于 @c GetValuesDesc 的展示文本。 */
        [[nodiscard]] std::string ToString() const override
        {
            return toString_(std::any_cast<ValueType>(val_));
        }

        /**
         * @brief 默认转换：经 @c std::istringstream 提取 @c T 。
         * @param[in] value 原始 argv 片段。
         * @return 转换后的值。
         * @throws Exception 转换失败时。
         */
        static ValueType DefaultConvert(ConvertFuncParamType value)
        {
            try
            {
                const std::string tmp(value);
                T buf{};
                std::istringstream ss(tmp);
                ss >> buf;
                return buf;
            }
            catch (const std::exception &ex)
            {
                throw Exception(CuStr::Appends(ex.what(), R"(: invalid literal: ")", value, R"(")"));
            }
        }

        /**
         * @brief 默认字符串化：流输出；@c bool 使用 @c std::boolalpha 。
         * @param[in] value 当前值。
         * @return 展示字符串。
         */
        static std::string DefaultToString(const ValueType &value)
        {
            std::ostringstream buf;
            if (std::is_same_v<bool, ValueType>)
            {
                buf << std::boolalpha << value;
            }
            else
            {
                buf << value;
            }
            return buf.str();
        }

    private:
        std::string name_;
        std::string desc_;
        std::any val_{};
        ConvertFuncType convert_;
        ToStringFuncType toString_;
    };

    /** @brief 枚举选项，默认用 @c CuEnum::TryFromString 转换。 */
        template <typename T, bool Required = false>
    class EnumArgument : public Argument<T, 1, Required>
    {
    public:
        /** @brief 基类 @c Argument<T,1,Required> 。 */
        using BaseType = Argument<T, 1, Required>;
        /** @brief 枚举值类型。 */
        using ValueType = T;

        /** @brief 转换函数内联参数类型。 */
        using ConvertFuncParamInlineType = typename SetValueTypeImp<1>::Type;
        /** @brief 转换函数参数类型。 */
        using ConvertFuncParamType = const ConvertFuncParamInlineType &;
        /** @brief 枚举转换函数类型。 */
        using ConvertFuncType = std::function<ValueType(ConvertFuncParamType)>;

        /** @brief 枚举值字符串化类型。 */
        using ToStringFuncType = std::function<std::string(const ValueType &)>;

        /**
         * @brief 构造带默认枚举值的选项。
         * @param[in] name 规范名。
         * @param[in] desc 说明。
         * @param[in] defaultValue 默认值。
         * @param[in] convert 默认 @c EnumDefaultConvert 。
         * @param[in] toString 默认 @c EnumDefaultToString 。
         */
        explicit EnumArgument(std::string name,
                              std::string desc,
                              ValueType defaultValue,
                              ConvertFuncType convert = EnumDefaultConvert,
                              ToStringFuncType toString = EnumDefaultToString)
            : BaseType(std::move(name), std::move(desc), std::move(defaultValue), convert, toString)
        {
        }

        /**
         * @brief 构造无默认值的枚举选项。
         * @param[in] name 规范名。
         * @param[in] desc 说明。
         * @param[in] convert 枚举转换函数。
         * @param[in] toString 字符串化函数。
         */
        explicit EnumArgument(std::string name,
                              std::string desc,
                              ConvertFuncType convert = EnumDefaultConvert,
                              ToStringFuncType toString = EnumDefaultToString)
            : BaseType(std::move(name), std::move(desc), convert, toString)
        {
        }

        /**
         * @brief 默认枚举转换：@c CuEnum::TryFromString 。
         * @param[in] value argv 中的名称。
         * @return 枚举值。
         */
        static ValueType EnumDefaultConvert(ConvertFuncParamType value)
        {
            try
            {
                return CuEnum::TryFromString<T>(value);
            }
            catch (const std::exception &ex)
            {
                throw Exception(CuStr::Appends(ex.what(), R"(: invalid literal: ")", value, R"(")"));
            }
        }

        /**
         * @brief 默认枚举字符串化：@c CuEnum::ToString 。
         * @param[in] value 枚举值。
         * @return 枚举名。
         */
        static std::string EnumDefaultToString(const ValueType &value)
        {
            return std::string(CuEnum::ToString(value));
        }

        /**
         * @brief 转为基类引用（供 @c Arguments::Add 重载）。
         * @return @c Argument 基类引用。
         */
        [[nodiscard]] explicit operator BaseType &()
        {
            return *reinterpret_cast<BaseType *>(this);
        }
    };

    /** @brief 无参开关选项（出现即为 @c true ）。 */
        template <bool Required = false>
    class BoolArgument : public Argument<bool, 0, Required>
    {
    public:
        /** @brief 基类类型。 */
        using BaseType = Argument<bool, 0, Required>;
        /** @brief 布尔值类型。 */
        using ValueType = bool;

        /** @brief 无参开关的原始参数类型。 */
        using ConvertFuncParamInlineType = typename SetValueTypeImp<0>::Type;
        /** @brief 转换函数参数类型。 */
        using ConvertFuncParamType = const ConvertFuncParamInlineType &;
        /** @brief 开关转换函数类型。 */
        using ConvertFuncType = std::function<ValueType(ConvertFuncParamType)>;

        /** @brief 布尔值字符串化类型。 */
        using ToStringFuncType = std::function<std::string(const ValueType &)>;

        /**
         * @brief 构造带默认布尔值的开关。
         * @param[in] name 规范名。
         * @param[in] desc 说明。
         * @param[in] defaultValue 未出现时的值。
         * @param[in] convert 出现时的转换（恒 @c true ）。
         * @param[in] toString 字符串化。
         */
        explicit BoolArgument(std::string name,
                              std::string desc,
                              ValueType defaultValue,
                              ConvertFuncType convert = EnumDefaultConvert,
                              ToStringFuncType toString = EnumDefaultToString)
            : BaseType(std::move(name), std::move(desc), std::move(defaultValue), convert, toString)
        {
        }

        /**
         * @brief 构造默认 @c false 的开关。
         * @param[in] name 规范名。
         * @param[in] desc 说明。
         * @param[in] convert 出现时的转换。
         * @param[in] toString 字符串化。
         */
        explicit BoolArgument(std::string name,
                              std::string desc,
                              ConvertFuncType convert = EnumDefaultConvert,
                              ToStringFuncType toString = EnumDefaultToString)
            : BaseType(std::move(name), std::move(desc), false, convert, toString)
        {
        }

        /**
         * @brief 开关出现时恒返回 @c true 。
         * @param[in] value 解析器占位（未使用）。
         * @return @c true 。
         */
        static ValueType EnumDefaultConvert(ConvertFuncParamType value)
        {
            return true;
        }

        /**
         * @brief 格式化为 @c "true" / @c "false" 。
         * @param[in] value 布尔值。
         * @return 小写字符串。
         */
        static std::string EnumDefaultToString(const ValueType &value)
        {
            return value ? "true" : "false";
        }

        /** @brief 转为基类引用。 @return 基类引用。 */
        [[nodiscard]] operator BaseType &()
        {
            return *reinterpret_cast<BaseType *>(this);
        }
    };

    /** @brief 选项表与 @c main 参数解析入口。 */
        class Arguments
    {
    public:
        /**
         * @brief 解析 @p argv[1..] 并写入已注册选项。
         * @param[in] argc @c main 的 argc
         * @param[in] argv @c main 的 argv
         * @throws Exception 未知选项、缺参或未满足必填项时
         *
         * @par Usage
         * @code
         * CuArgs::Argument<int> port("port", "TCP port", 8080);
         * CuArgs::Arguments args;
         * args.Add(port);
         * args.Parse(argc, argv);
         * int p = args.Value(port);
         * @endcode
         */
        void Parse(const int argc, const char **argv)
        {
            const auto reqCheck = [&]
            {
                return CuRanges::FindIf(args_,
                                            [](const auto &pair)
                                            { return pair.second->IsRequired() && pair.second->Empty(); });
            };

            if (argc == 1 && reqCheck() != args_.end())
                throw Exception("at least one option must be specified");

            for (auto i = 1; i < argc; ++i)
            {
                auto pos = args_.find(argv[i]);
                ArgLengthType def = 0;
                if (pos == args_.end())
                {
                    pos = args_.find("");
                    def = 1;
                }
                if (pos != args_.end())
                {
                    if (const auto len = pos->second->GetArgLength(); len + i - def < argc)
                    {
                        auto setValue = [&]() -> IArgument::SetValueType
                        {
                            switch (len)
                            {
                            case 0:
                                return {std::nullopt};
                            case 1:
                                return {argv[i + 1 - def]};
                            default:
                                std::vector<std::string_view> values{};
                                for (auto j = 0; j < len; ++j)
                                {
                                    values.emplace_back(argv[i + j + 1 - def]);
                                }
                                return {values};
                            }
                        }();
                        pos->second->Set(setValue);
                        i += len - def;
                    }
                    else
                    {
                        throw Exception(CuStr::Appends("missing argument for option: ", argv[i]));
                    }
                }
                else
                {
                    throw Exception(CuStr::Appends("unrecognized option: ", argv[i]));
                }
            }
            if (const auto p = reqCheck(); p != args_.end())
                throw Exception(CuStr::Appends("missing option: ", p->second->GetName()));
        }

    private:
        void checkAdd(const std::string& name, IArgument* arg)
        {
            if (args_.contains(name))
            {
                throw Exception(CuStr::Appends("\"", name, "\" existed"));
            }
            args_[name] = arg;
        }

        template <typename T>
        void addImpl(T &arg)
        {
            checkAdd(arg.GetName(), &arg);
            for (const auto & alias : arg.Alias)
            {
                checkAdd(alias, &arg);
            }
        }

    public:
        /**
         * @brief 注册一个 @c Argument 及其别名。
         * @param[inout] arg 待注册选项。
         */
        template <typename T, ArgLengthType ArgLength, bool Required>
        void Add(Argument<T, ArgLength, Required> &arg)
        {
            addImpl(arg);
        }

        /**
         * @brief 注册 @c EnumArgument 。
         * @param[inout] arg 枚举选项。
         */
        template <typename T, bool Required>
        void Add(EnumArgument<T, Required> &arg)
        {
            addImpl(arg);
        }

        /**
         * @brief 注册 @c BoolArgument 。
         * @param[inout] arg 布尔开关。
         */
        template <bool Required>
        void Add(BoolArgument<Required> &arg)
        {
            addImpl(arg);
        }

        /**
         * @brief 批量注册多个选项。
         * @param[inout] args 各选项引用。
         */
        template <typename... Args>
        void Add(Args &...args)
        {
            (Add(args), ...);
        }

        /**
         * @brief 生成所有已注册选项的对齐帮助文本。
         * @return 每行 @c "name[,alias...]" 加描述。
         */
        [[nodiscard]] std::string GetDesc() const
        {
            std::unordered_set<IArgument *> seen{};
            struct Item
            {
                std::string display;
                IArgument *arg = nullptr;
                bool operator>(const Item &o) const { return display > o.display; }
            };
            std::priority_queue<Item, std::vector<Item>, std::greater<>> item{};
            std::size_t maxLen = 0;
            for (const auto &[k, v] : args_)
            {
                // Only emit the canonical name entry. Inserting into `seen` before this
                // check races with unordered_map iteration order: visiting an alias key
                // first would mark the arg seen and drop it from the description.
                if (k != v->GetName())
                    continue;
                if (!seen.insert(v).second)
                    continue;
                std::string name = v->GetName();
                for (const auto &alias : v->Alias)
                {
                    name.push_back(',');
                    name.append(alias);
                }
                maxLen = std::max(maxLen, name.length());
                item.push(Item{std::move(name), v});
            }

            std::string ss;
            while (!item.empty())
            {
                const auto cur = item.top();
                item.pop();
                ss.append(CuStr::Appends("\"", cur.display, "\"", std::string(maxLen - cur.display.length(), ' '), ": ",
                                         cur.arg->GetDesc(), "\n"));
            }
            return ss;
        }

        /**
         * @brief 已解析且非空选项的当前值说明。
         * @return 多行 @c "name : value" 。
         */
                [[nodiscard]] std::string GetValuesDesc() const
        {
            std::unordered_set<IArgument *> seen{};
            std::priority_queue<std::string, std::vector<std::string>, std::greater<>> item{};
            std::size_t maxLen = 0;
            for (const auto &[k, v] : args_)
            {
                if (v->Empty())
                    continue;
                if (k != v->GetName())
                    continue;
                if (!seen.insert(v).second)
                    continue;
                if (const auto len = k.length(); len > maxLen)
                    maxLen = len;
                item.push(k);
            }

            std::string ss;
            while (!item.empty())
            {
                const auto &i = item.top();
                ss.append(CuStr::Combine("Arguments [info]: ", "\"", i, "\"", std::string(maxLen - i.length(), ' '), ": ",
                                         args_.at(i)->ToString(), "\n"));
                item.pop();
            }
            return ss;
        }

        /**
         * @brief 取值；空或未设置时抛异常。
         * @tparam T 值类型。
         * @param[in] arg 已注册选项。
         * @return 当前值。
         */
        template <typename T, ArgLengthType Len, bool Required>
                [[nodiscard]] T Value(const Argument<T, Len, Required> &arg) const
        {
            try
            {
                return {Get<T, Len>(arg).value()};
            }
            catch (const std::exception &e)
            {
                throw Exception(CuStr::Appends("[arg:", args_.at(arg.GetName())->GetName(), "] ", e.what()));
            }
        }

        /**
         * @brief 可选取值。
         * @tparam T 值类型。
         * @param[in] arg 已注册选项。
         * @return 有值时为 @c optional ，否则 @c nullopt 。
         */
        template <typename T, ArgLengthType Len, bool Required>
                [[nodiscard]] std::optional<T> Get(const Argument<T, Len, Required> &arg) const
        {
            auto it = args_.find(arg.GetName());
            if (it == args_.end()) throw Exception(CuStr::Appends("[arg:", arg.GetName(), "] Option not found"));

            const auto* ia = it->second;
            return ia->Empty() ? std::nullopt : std::make_optional(std::any_cast<T>(ia->Get()));
        }

        /**
         * @brief 按名称访问已注册选项（可能为别名键）。
         * @param[in] arg map 键（规范名或别名）。
         * @return 选项指针；不存在时抛异常。
         */
        [[nodiscard]] IArgument *operator[](const std::string &arg)
        {
            return args_.at(arg);
        }

        /**
         * @brief 按 @c Argument 实例访问。
         * @param[in] arg 已注册选项引用。
         * @return 同一指针对象。
         */
        template <typename T, ArgLengthType Len, bool Required>
        [[nodiscard]] IArgument *operator[](const Argument<T, Len, Required> &arg)
        {
            return args_.at(arg.GetName());
        }

    private:
        std::unordered_map<std::string, IArgument *> args_;
    };
}
