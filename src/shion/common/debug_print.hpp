#ifndef SHION_DEBUG_PRINT_HPP_
#define SHION_DEBUG_PRINT_HPP_

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#include <type_traits>
#include <source_location>
#include <format>
#include <syncstream>
#include <print>
#include <iostream>
#endif

namespace SHION_NAMESPACE
{

namespace detail
{

consteval bool is_ordinary_literal_encoding_utf8() noexcept
{
#if defined(_MSVC_EXECUTION_CHARACTER_SET) && _MSVC_EXECUTION_CHARACTER_SET == 65001 // Unicode (UTF-8) == 65001
    return true;
#else
    return false;
#endif
}

}

SHION_EXPORT extern SHION_API std::basic_ostream<char>& cdbg; // broken on clang-cl: https://github.com/llvm/llvm-project/issues/173997 
SHION_EXPORT SHION_API std::basic_ostream<char>& get_cdbg(); // workaround

template <typename CharT, typename... Args>
class basic_src_format_string
{
public:
	using fmt_type = std::basic_format_string<CharT, Args...>;
	using str_type = std::basic_string_view<CharT>;

	template <std::convertible_to<str_type> Str>
	consteval basic_src_format_string(const Str& fmt, std::source_location loc = std::source_location::current()) :
		_fmt(static_cast<str_type>(fmt)),
		_loc(loc)
	{
	}
	
	constexpr basic_src_format_string(std::source_location loc = std::source_location::current()) requires(sizeof...(Args) == 0) :
		_fmt(),
		_loc(loc)
	{
	}
	
	constexpr auto get_fmt() const noexcept -> fmt_type const&
	{
		return _fmt;
	}
	
	constexpr auto get_loc() const noexcept -> std::source_location const&
	{
		return _loc;
	}

private:
	fmt_type             _fmt;
	std::source_location _loc;
};

template <typename... Args>
using src_format_string = basic_src_format_string<char, Args...>;

namespace detail
{

void SHION_API src_print_impl(std::ostream& stream, std::source_location loc, std::string_view fmt, std::format_args args);

}

SHION_EXPORT template <typename... Args>
auto src_format(src_format_string<std::type_identity_t<Args>...> const& fmt, Args&&... args)
{
	return std::format("[{}:{}]: ", fmt.get_loc().file_name(), fmt.get_loc().line())
		   + std::vformat(fmt, std::make_format_args(args...));
}

SHION_EXPORT template <typename... Args>
void src_print(std::ostream& stream, src_format_string<std::type_identity_t<Args>...> const& fmt, Args&&... args)
{
	detail::src_print_impl(stream, fmt.get_loc(), fmt.get_fmt().get(), std::make_format_args(args...));
}

SHION_EXPORT template <typename... Args>
void src_print(src_format_string<std::type_identity_t<Args>...> const& fmt, Args&&... args)
{
	return detail::src_print_impl(std::cout, fmt.get_loc(), fmt.get_fmt().get(), std::make_format_args(args...));
}

SHION_EXPORT template <typename... Args>
void debug_print(
	[[maybe_unused]] std::ostream& stream,
	[[maybe_unused]] src_format_string<std::type_identity_t<Args>...> const& fmt,
	[[maybe_unused]] Args&&... args
)
{
#if SHION_DEBUG
	return detail::src_print_impl(stream, fmt.get_loc(), fmt.get_fmt().get(), std::make_format_args(args...));
#endif
}

SHION_EXPORT template <typename... Args>
void debug_print(
	[[maybe_unused]] src_format_string<std::type_identity_t<Args>...> const& fmt,
	[[maybe_unused]] Args&&... args
)
{
#if SHION_DEBUG
	#if SHION_MSVC && SHION_SHARED && defined(__clang__)
	auto& stream = get_cdbg();
	#else
	auto& stream = cdbg;
	#endif
	return detail::src_print_impl(stream, fmt.get_loc(), fmt.get_fmt().get(), std::make_format_args(args...));
#endif
}

}

#endif // SHION_DEBUG_PRINT_HPP_
