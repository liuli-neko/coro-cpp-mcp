#pragma once

#include "ccmcp/global/global.hpp"

#include "capabilities.hpp"

#include <ilias/io/error.hpp>
#include <nekoproto/global/reflect.hpp>
#include <nekoproto/serialization/json/schema.hpp>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

CCMCP_BN

namespace traits {
template <typename CallableT>
struct ToolFunctionTraits {
    static_assert(
        std::is_function_v<CallableT>,
        "ToolFunction parameters or return values ​​must be serializable, and parameters must be structures.");
    static_assert(!std::is_function_v<CallableT>, "ToolFunction must be a function");
};
template <typename Ret, typename SerializableT>
    requires nekoproto::is_reflectable_v<SerializableT> &&
             nekoproto::has_named_reflection_v<SerializableT>
struct ToolFunctionTraits<Ret(SerializableT)> {
    using ParamsT = SerializableT;
    using ReturnT = Ret;
#if __cpp_lib_move_only_function >= 202110L
    using FunctionT    = std::move_only_function<ilias::IoTask<ReturnT>(ParamsT)>;
    using FunctionTRaw = std::move_only_function<ReturnT(ParamsT)>;
#else
    using FunctionT    = std::function<ilias::IoTask<ReturnT>(ParamsT)>;
    using FunctionTRaw = std::function<ReturnT(ParamsT)>;
#endif
    auto operator()(ParamsT&& params) const { return function(std::forward<ParamsT>(params)); }

protected:
    mutable FunctionT function;
};
template <typename Ret, typename SerializableT>
    requires nekoproto::is_reflectable_v<SerializableT> &&
             nekoproto::has_named_reflection_v<SerializableT>
struct ToolFunctionTraits<std::function<Ret(SerializableT)>> {
    using ParamsT = SerializableT;
    using ReturnT = Ret;
#if __cpp_lib_move_only_function >= 202110L
    using FunctionT    = std::move_only_function<ilias::IoTask<ReturnT>(ParamsT)>;
    using FunctionTRaw = std::move_only_function<ReturnT(ParamsT)>;
#else
    using FunctionT    = std::function<ilias::IoTask<ReturnT>(ParamsT)>;
    using FunctionTRaw = std::function<ReturnT(ParamsT)>;
#endif

    auto operator()(ParamsT&& params) const { return function(std::forward<ParamsT>(params)); }

protected:
    mutable FunctionT function;
};
template <typename Ret>
struct ToolFunctionTraits<Ret()> {
    using ParamsT = void;
    using ReturnT = Ret;
#if __cpp_lib_move_only_function >= 202110L
    using FunctionT    = std::move_only_function<ilias::IoTask<ReturnT>()>;
    using FunctionTRaw = std::move_only_function<ReturnT()>;
#else
    using FunctionT    = std::function<ilias::IoTask<ReturnT>()>;
    using FunctionTRaw = std::function<ReturnT()>;
#endif

    auto operator()() const { return function(); }

protected:
    mutable FunctionT function;
};
template <typename Ret>
struct ToolFunctionTraits<std::function<Ret()>> {
    using ParamsT = void;
    using ReturnT = Ret;
#if __cpp_lib_move_only_function >= 202110L
    using FunctionT    = std::move_only_function<ilias::IoTask<ReturnT>()>;
    using FunctionTRaw = std::move_only_function<ReturnT()>;
#else
    using FunctionT    = std::function<ilias::IoTask<ReturnT>()>;
    using FunctionTRaw = std::function<ReturnT()>;
#endif

    auto operator()() const { return function(); }

protected:
    mutable FunctionT function;
};
} // namespace traits

template <typename T>
struct DynamicToolFunction : traits::ToolFunctionTraits<T> {
    using TypeTraits   = traits::ToolFunctionTraits<T>;
    using ParamsT      = TypeTraits::ParamsT;
    using ReturnT      = TypeTraits::ReturnT;
    using FunctionT    = TypeTraits::FunctionT;
    using FunctionTRaw = TypeTraits::FunctionTRaw;

    DynamicToolFunction(std::string_view name, std::string_view description) : name(name), description(description) {}

    auto tool() -> Tool {
        Tool tl;
        tl.name        = std::string(name);
        tl.description = description;
        JsonSchema inputSchema;
        if constexpr (!std::is_void_v<ParamsT>) {
            inputSchema.properties = std::map<std::string, JsonSchema>();
            for (const auto& [pname, desc] : paramsDescription) {
                (*inputSchema.properties)[std::string(pname)].description = desc;
            }
            generateSchema<ParamsT>(ParamsT{}, inputSchema);
        } else {
            inputSchema.type       = "object";
            inputSchema.properties = std::map<std::string, JsonSchema>();
        }
        tl.inputSchema = std::make_shared<JsonSchema>(std::move(inputSchema));
        return tl;
    }

    auto& operator=(FunctionTRaw func) {
        if constexpr (std::is_void_v<ParamsT>) {
            this->function = [func = std::move(func)]() mutable -> ilias::IoTask<ReturnT> {
                co_return func();
            };
        } else {
            this->function = [func = std::move(func)](ParamsT params) mutable -> ilias::IoTask<ReturnT> {
                co_return func(std::move(params));
            };
        }
        return *this;
    }
    auto& operator=(FunctionT func) {
        this->function = std::move(func);
        return *this;
    }
    operator bool() const { return this->function != nullptr; }

    std::string name;
    std::map<std::string_view, std::string> paramsDescription;
    std::string description;
};

template <typename T, nekoproto::ConstexprString FuncName>
struct ToolFunction : DynamicToolFunction<T> {
    ToolFunction(std::string_view description) : DynamicToolFunction<T>(FuncName.view(), description) {}
    using DynamicToolFunction<T>::operator=;
    constexpr static std::string_view name = FuncName.view();
};

template <auto StaticFunction, nekoproto::ConstexprString FuncName = "">
struct ToolFunctionS
    : DynamicToolFunction<typename nekoproto::detail::FunctionTraits<decltype(StaticFunction)>::function_type> {
    using FunctionType = typename nekoproto::detail::FunctionTraits<decltype(StaticFunction)>::function_type;
    ToolFunctionS(std::string_view description) : DynamicToolFunction<FunctionType>(name, description) {
        DynamicToolFunction<FunctionType>::operator=(std::function(StaticFunction));
    }
    constexpr static std::string_view name =
        FuncName.view() == "" ? nekoproto::detail::func_nameof<StaticFunction> : FuncName.view();
};

CCMCP_EN
