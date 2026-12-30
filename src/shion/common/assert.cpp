#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
	#include <shion/common/assert.hpp>
	#if !SHION_IMPORT_STD
		#include <string>
		#include <cstdlib>
		#include <filesystem>
		#include <iostream>
		#include <syncstream>
		#include <algorithm>
		#include <ranges>
		#include <atomic>
	#endif

	#if _WIN32
		#include <Windows.h>
		#include <corecrt.h>
	#endif

	#if SHION_IMPORT_STD
	import std;
	#endif
#endif

namespace SHION_NAMESPACE
{

namespace
{

#if SHION_MSVC
[[maybe_unused]] auto towstring(std::string_view in)-> std::wstring
{
	std::wstring str;

	size_t sz{};
	mbstowcs_s(&sz, nullptr, 0, in.data(), in.size());
	str.resize_and_overwrite(sz, [&](wchar_t* buf, std::size_t len) noexcept {
		mbstowcs_s(nullptr, buf, len, in.data(), in.size());
		return sz;
	});
	return str;
}

[[maybe_unused]] auto tostring(std::wstring_view in) -> std::string
{
	std::string str;

	size_t sz{};
	wcstombs_s(&sz, nullptr, 0, in.data(), in.size());
	str.resize_and_overwrite(sz, [&](char* buf, std::size_t len) noexcept {
		wcstombs_s(nullptr, buf, len, in.data(), in.size());
		return sz;
	});
	return str;
}
#endif

[[maybe_unused]] auto tostring(std::string_view in) -> std::string
{
	return std::string{in};
}

}

[[noreturn]] SHION_API void default_assert_handler(
	std::string_view msg,
	std::source_location where
)
{
	auto report = [&](auto path) {
#if SHION_MSVC and not defined(NDEBUG)
		if constexpr (std::convertible_to<decltype(path), const wchar_t*>)
		{
			_wassert(towstring(msg).c_str(), path, where.line());
		}
		else
		{
			_wassert(towstring(msg).c_str(), towstring(path).c_str(), where.line());
		}
#else
	//std::osyncstream oss(std::cerr);
	std::cerr << "Assertion failed: " << msg << "\n"
		<< "\tFile " << tostring(path) << ":" << where.line() << std::endl;
#endif
	};

	std::string_view filename = where.file_name();
#if defined(SHION_BUILD_ROOT)
	auto root = std::filesystem::path(SHION_BUILD_ROOT);
	auto failure = std::filesystem::path(filename);
	if (auto [failIt, rootIt] = std::ranges::mismatch(failure, root); rootIt == root.end())
	{
		std::filesystem::path relative;
		while (failIt != failure.end())
		{
			relative /= *failIt;
			++failIt;
		}
		report(relative.generic_string());
	}
#endif
	report(where.file_name());
	std::abort();
};

std::atomic<assert_handler> g_assert_handler = &default_assert_handler;

void assert_failure_handler::operator()(
	std::string_view condition,
	std::string_view msg
)
{
	(*g_assert_handler)(std::format("Assertion '{}' failed: {}", condition, msg), where);
	std::abort();
}

void assert_failure_handler::operator()(
	std::string_view condition
)
{
	(*g_assert_handler)(std::format("Assertion '{}' failed", condition), where);
	std::abort();
}

void assert_failure_handler::impl(
	std::string_view condition,
	std::string_view fmt,
	std::format_args args
)
{
	std::string val = std::string("Assertion ");
	val += '\'';
	val += condition;
	val += "\' failed: ";
	val += std::vformat(fmt, args);
	(*g_assert_handler)(val, where);
	std::abort();
}

}
