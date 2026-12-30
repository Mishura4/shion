#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
	#include <shion/common/debug_print.hpp>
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

	#if SHION_MSVC
		#include <Windows.h>
		#include <corecrt.h>
	#endif

	#if SHION_IMPORT_STD
	import std;
	#endif
#endif

#if SHION_MSVC

namespace SHION_NAMESPACE
{

namespace
{

template <class CharT, class TraitsT = std::char_traits<CharT>>
class basic_debugbuf : public std::basic_stringbuf<CharT, TraitsT>
{
public:
	~basic_debugbuf() override
	{
		sync();
	}

protected:
	int sync() final
	{
		output_debug_string(this->str().c_str());
		this->str(std::basic_string<CharT>()); // Clear the string buffer

		return 0;
	}

	void output_debug_string([[maybe_unused]] CharT const *text)
	{
	}
};

template<>
void basic_debugbuf<char>::output_debug_string(const char *text)
{
	::OutputDebugStringA(text);
}

template<>
void basic_debugbuf<wchar_t>::output_debug_string(const wchar_t *text)
{
	::OutputDebugStringW(text);
}

thread_local basic_debugbuf<char> debug_cbuffer;
std::basic_ostream<char> dcout_impl = std::basic_ostream{ new basic_debugbuf<char>() };

}

}

std::basic_ostream<char>& shion::cdbg = shion::dcout_impl;

#else

std::basic_ostream<char>& SHION_API shion::cdbg = std::cerr;

#endif

std::basic_ostream<char>& shion::get_cdbg()
{
	return shion::cdbg;
}

namespace SHION_NAMESPACE
{

void detail::src_print_impl(std::ostream& stream, std::source_location loc, std::string_view fmt, std::format_args args)
{
#if defined(__cpp_lib_syncbuf) && __cpp_lib_syncbuf >= 201803LL
	std::osyncstream lock(stream);
	auto& s = lock;
#else
	auto& s = stream;
#endif
	s << '[' << loc.file_name() << '.' << loc.line() << "] ";
	s << std::vformat(fmt, args);
	s << std::endl;
}

}
