#ifndef SHION_TYPES_H_
#define SHION_TYPES_H_

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#  include <cstddef>
#  include <cstdint>
#  include <chrono>
#  include <type_traits>
#endif /* !SHION_BUILDING_MODULES */

SHION_EXPORT namespace SHION_NAMESPACE
{

inline namespace aliases
{

inline namespace integers
{

using schar = signed char;
using uchar = unsigned char;
using byte = std::byte;
using uint = unsigned int;
using ulong = unsigned long;
using ushort = unsigned short;
using ull = unsigned long long;

using uint8 = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using int8 = std::int8_t;
using int16 = std::int16_t;
using int32 = std::int32_t;
using int64 = std::int64_t;

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using intptr = std::intptr_t;

using size_t = std::size_t;

using ssize_t = std::ptrdiff_t;

}

using app_clock = std::chrono::steady_clock;
using app_time = app_clock::time_point;
using app_duration = app_clock::duration;

using wall_clock = std::chrono::system_clock;
using wall_time = wall_clock::time_point;
using wall_duration = wall_clock::duration;

}

struct wildcard {
	wildcard() = default;
	
	template <typename T>
	constexpr wildcard(T&&) noexcept {}
	
	template <typename T>
	constexpr operator T() noexcept(std::is_nothrow_constructible_v<T>) {
		return {};
	}
};

struct noop_t {
	template <typename... Args>
	constexpr void operator()(Args&&...) const noexcept {
	}
};

struct noop_r_t {
	template <typename... Args>
	constexpr wildcard operator()(Args&&...) const noexcept {
		return {};
	}
};

inline constexpr auto noop = noop_t{};
inline constexpr auto noop_r = noop_r_t{};

namespace detail
{

void _literal_failure();

}

template <std::equality_comparable auto N>
struct literal
{
	using type = decltype(N);
	
	consteval literal(decltype(N) value) noexcept
	{
		if (value != N)
			detail::_literal_failure();
	};
	
	constexpr operator const type&() const noexcept
	{
		return N;
	}
};

struct empty {};

struct dummy_t {};

inline constexpr auto dummy = dummy_t{};

template <typename T>
using complete = std::conditional_t<std::is_void_v<T>, dummy_t, T>;

template <auto V>
struct constant { inline constexpr static auto value = V; };

template <auto V>
inline constexpr auto constant_v = constant<V>::value;

template <typename T>
requires (!std::same_as<T, T>)
struct ill_formed_t {};

template <typename T>
concept unsatisfyable = false;

template <typename T>
concept storage_byte = std::same_as<typename std::remove_cv<T>::type, std::byte> || std::same_as<typename std::remove_cv<T>::type, unsigned char>;

template <typename T>
concept storage_range = std::ranges::range<T> && storage_byte<std::ranges::range_value_t<T>>;

template <typename T>
concept storage_pointer = std::is_pointer_v<T> && storage_byte<typename std::remove_pointer<typename std::decay<T>::type>::type>;

template <typename T>
concept storage_range_like = std::is_class_v<typename std::remove_cvref<T>::type> && storage_byte<typename std::remove_cvref_t<T>::value_type>;

template <typename T>
concept storage_buffer = storage_range<T>
	|| (std::is_pointer_v<typename std::remove_cvref<T>::type> && storage_byte<typename std::remove_pointer<typename std::remove_cvref<T>::type>::type>)
	|| (std::is_class_v<typename std::remove_cvref<T>::type> && storage_byte<typename std::remove_cvref_t<T>::value_type>);

struct uninitialized_t {};

inline constexpr auto uninitialized = uninitialized_t{};

template <typename... Args>
inline constexpr std::size_t padded_size = 0;

template <typename T, typename U, typename... Args>
inline constexpr std::size_t padded_size<T, U, Args...> = (sizeof(T) + ((sizeof(T) % alignof(U) == 0) ? 0 : alignof(U) - sizeof(T) % alignof(U))) + padded_size<U, Args...>;

template <typename T>
inline constexpr std::size_t padded_size<T> = sizeof(T);

template <size_t N, typename... Args>
using padding_bytes = std::byte[N - (padded_size<Args...> % N)];

static_assert(std::same_as<padding_bytes<64, char>, std::byte[64 - 1]>);
static_assert(std::same_as<padding_bytes<64, int, char>, std::byte[64 - alignof(int) - alignof(char)]>);
static_assert(std::same_as<padding_bytes<64, char, int>, std::byte[64 - alignof(int) * 2]>);
static_assert(std::same_as<padding_bytes<64, void*[64 / alignof(void*)], int>, std::byte[64 - alignof(int)]>);

// I really don't want to put this here, but because MSVC struggles to
// export partial specializations of third-party types,
// std::tuple_size<shion::tuple<...>> isn't exported.
// Long story short, we need to forward declare this here,
// because we want to declare some helpers in meta.ixx
// because we can't use std::tuple_size directly for things like fixed_size_range.

}

#endif /* SHION_TYPES_H_ */
