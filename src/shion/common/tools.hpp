#ifndef SHION_TOOLS_TOOLS_H_
#define SHION_TOOLS_TOOLS_H_

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#    include <utility>
#    include <functional>
#    include <optional>
#    include <memory>
#    include <cassert>
#    include <ranges>
#    include <optional>
#    include <memory>
#endif

namespace shion
{

SHION_EXPORT struct inconstructible final {
	inconstructible() = delete;
	inconstructible(const inconstructible&) = delete;
	inconstructible(inconstructible&&) = delete;
	auto& operator=(const inconstructible&) = delete;
	auto& operator=(inconstructible&&) = delete;
	~inconstructible() = delete;
};

SHION_EXPORT template <typename T>
using non_void = typename std::conditional<std::is_void<T>::value, inconstructible, T>;

SHION_EXPORT template <typename Allocator, typename RebindTo, typename DefaultAllocator = std::allocator<void>>
using allocator_rebind = std::allocator_traits<std::conditional_t<std::is_void_v<Allocator>, DefaultAllocator, Allocator>>::template rebind_alloc<RebindTo>;

SHION_EXPORT template <typename T>
struct make_complete_t
{
	using type = std::conditional_t<std::is_void_v<T>, empty, T>;
};

SHION_EXPORT template <typename T>
using make_complete = typename make_complete_t<T>::type;

template <template <class...> class Container>
constexpr auto to_impl = []<typename Rng, typename... Args>(Rng&& range, Args&&... args) {
	namespace stdr = std::ranges;
	using range_t = std::remove_cvref_t<Rng>;
	using value_t = stdr::range_value_t<range_t>;
	using iter_t = std::ranges::iterator_t<Rng>;

	auto begin = stdr::begin(range);
	auto end = stdr::end(range);
	if constexpr (requires { Container(std::declval<iter_t>(), std::declval<iter_t>(), args...); })  {
		return Container(begin, end, std::forward<Args>(args)...);
	} else if constexpr (stdr::contiguous_range<range_t> && stdr::sized_range<range_t>) {
		if constexpr ( requires { Container(std::declval<std::add_pointer_t<value_t>>(), std::declval<size_t>(), args...); } ) {
			return Container(&(*begin), std::ranges::size(range), std::forward<Args>(args)...);
		}
	}
	// idk, pray
};

SHION_EXPORT template <typename T, typename U>
constexpr bool same_type_value(T&& lhs, U&& rhs) noexcept {
	if constexpr (!std::is_same_v<std::remove_cvref_t<T>, std::remove_cvref_t<U>>) {
		return false;
	} else {
		return lhs == rhs;
	}
}

/**
 * An attempt at https://en.cppreference.com/w/cpp/ranges/to
 */
SHION_EXPORT template <template <class...> class Container, typename Rng, typename... Args>
requires (std::ranges::range<std::remove_cvref_t<Rng>>)
constexpr auto to(Rng&& range, Args&&... args) {
	return to_impl<Container>(std::forward<Rng>(range), std::forward<Args>(args)...);
}

SHION_EXPORT template <template <typename...> typename Container, typename... Args>
struct to_closure {
	std::tuple<Args...> args;

	template <typename Lhs>
	requires (std::ranges::input_range<std::remove_cvref_t<Lhs>>)
	friend constexpr auto operator|(Lhs&& lhs, to_closure<Container, Args...> const& rhs) {
		return []<size_t... Ns>(Lhs rng, const std::tuple<Args...>& args_, std::index_sequence<Ns...>) {
			return to_impl<Container>(std::forward<Lhs>(rng), std::get<Ns>(args_)...);
		}(static_cast<Lhs>(lhs), rhs.args, std::make_index_sequence<sizeof...(Args)>{});
	}
};

template <template <typename...> typename Container>
struct to_closure<Container> {
	template <typename Lhs>
	requires (std::ranges::input_range<std::remove_cvref_t<Lhs>>)
	friend constexpr auto operator|(Lhs&& lhs, to_closure<Container> const&) {
		return to_impl<Container>(std::forward<Lhs>(lhs));
	}
};

SHION_EXPORT template <template <typename...> typename Container, typename... Args>
constexpr auto to(Args&&... args) {
	if constexpr (sizeof...(Args) > 0) {
		return to_closure<Container, Args...>{std::forward_as_tuple<Args...>(args...)};
	} else {
		return to_closure<Container, Args...>{};
	}
}

SHION_EXPORT template <typename To, typename From>
inline constexpr bool is_compatible_reference = false;

template <typename T, typename U>
inline constexpr bool is_compatible_reference<T&, U&> = true;

template <typename T, typename U>
inline constexpr bool is_compatible_reference<const T&, U&> = true;

template <typename T, typename U>
inline constexpr bool is_compatible_reference<T&&, U&&> = true;

template <typename T, typename U>
inline constexpr bool is_compatible_reference<const T&&, U&&> = true;

SHION_EXPORT template <std::signed_integral T = int>
inline constexpr T bool_to_sign(bool value) noexcept
{
	return (static_cast<T>(value) * 2 - 1);
}

SHION_EXPORT template <typename T>
class and_then {
public:
	template <typename U>
	constexpr and_then(U&& fun) noexcept(std::is_nothrow_constructible_v<T, U>) : _fun{std::forward<U>(fun)} {}
	constexpr and_then(and_then const&) = default;
	constexpr and_then(and_then&&) = default;

	constexpr and_then &operator=(and_then const&) = default;
	constexpr and_then &operator=(and_then&&) = default;

	constexpr ~and_then() {
		std::invoke(_fun);
	}
private:
	T _fun;
};

SHION_EXPORT template <typename T>
and_then(T t) -> and_then<T>;

SHION_EXPORT template <typename T = void>
struct hash
{
	static auto operator()(const T& v)
	{
		return std::hash<T>{}(v);
	}
};

template <>
struct hash<void>
{
	using is_transparent = std::true_type;

	template <typename T>
	static auto operator()(const T& v)
	{
		return hash<T>{}(v);
	}
};

SHION_EXPORT template <typename T, typename Hash = hash<>>
size_t hash_mix(size_t a, const T& v, Hash h = {})
{
	return a + 0x9e3779b9 + h(v);
}

SHION_EXPORT template <typename T, typename U, typename Hash = hash<>>
size_t hash_combine(const T& lhs, const U& rhs, Hash = {})
{
	return h(lhs) + 0x9e3779b9 + h(rhs);
}

SHION_EXPORT struct rethrow_t
{
	template <typename T>
	[[noreturn]] static constexpr void operator()(const T& v)
	{
		throw v;
	}

	template <typename T>
	[[noreturn]] static constexpr void operator()(std::exception_ptr ptr)
	{
		std::rethrow_exception(ptr);
	}

	template <typename T>
	[[noreturn]] static constexpr void operator()(std::exception_ptr ptr, std::in_place_t)
	{
		throw ptr;
	}
};

SHION_EXPORT inline constexpr auto rethrow = rethrow_t{};

namespace detail
{

template <size_t N, typename V>
constexpr auto do_get(V&& value) -> decltype(auto)
{
	using std::get;
	return get<N>(static_cast<V&&>(value));
}

template <typename T, typename V>
constexpr auto do_get(V&& value) -> decltype(auto)
{
	using std::get;
	return get<T>(static_cast<V&&>(value));
}

template <size_t N, typename V>
constexpr auto do_get_unchecked(V&& value) -> decltype(auto)
{
	return get_unchecked<N>(static_cast<V&&>(value));
}

template <typename T, typename V>
constexpr auto do_get_unchecked(V&& value) -> decltype(auto)
{
	using std::get;
	return get_unchecked<T>(static_cast<V&&>(value));
}

}

SHION_EXPORT template <size_t N, typename V>
constexpr auto get(V&& value) -> decltype(auto)
{
	using std::get;
	return detail::do_get<N>(static_cast<V&&>(value));
}

SHION_EXPORT template <typename T, typename V>
constexpr auto get(V&& value) -> decltype(auto)
{
	using std::get;
	return detail::do_get<T>(static_cast<V&&>(value));
}

SHION_EXPORT template <size_t N, typename V>
constexpr auto get_unchecked(V&& value) -> decltype(auto)
{
	return detail::do_get_unchecked<N>(static_cast<V&&>(value));
}

SHION_EXPORT template <typename T, typename V>
constexpr auto get_unchecked(V&& value) -> decltype(auto)
{
	return detail::do_get_unchecked<T>(static_cast<V&&>(value));
}

SHION_EXPORT template <typename T>
class observer_ptr
{
public:
	constexpr observer_ptr() noexcept = default;
	constexpr observer_ptr(const observer_ptr&) = default;
	constexpr observer_ptr(observer_ptr&& other) noexcept :
		_ptr(std::exchange(other._ptr, nullptr))
	{}
	
	explicit(false) constexpr observer_ptr(T* ptr) noexcept : _ptr(ptr)
	{
	}
	
	explicit(false) constexpr observer_ptr(std::nullptr_t) noexcept : _ptr(nullptr)
	{
	}
	
	constexpr auto operator=(const observer_ptr&) -> observer_ptr& = default;
	constexpr auto operator=(observer_ptr&& other) noexcept -> observer_ptr&
	{
		_ptr = std::exchange(other._ptr, nullptr);
		return *this;
	}
	
	constexpr auto operator*() -> T&
	{
		SHION_ASSERT(_ptr != nullptr);
		return *_ptr;
	}
	
	constexpr auto operator->() -> T*
	{
		SHION_ASSERT(_ptr != nullptr);
		return _ptr;
	}
	
	constexpr explicit operator bool() const noexcept
	{
		return _ptr != nullptr;
	}
	
	constexpr operator T*() const noexcept
	{
		return _ptr;
	}
	
	constexpr friend void swap(observer_ptr& lhs, observer_ptr& rhs) noexcept
	{
		std::swap(lhs._ptr, rhs._ptr);
	}
	
	constexpr friend auto operator<=>(const observer_ptr&, const observer_ptr&) = default;

private:
	T* _ptr;
};

SHION_EXPORT struct move_only_skeleton
{
	constexpr move_only_skeleton() = default;
	constexpr move_only_skeleton(move_only_skeleton&&) = default;
	constexpr move_only_skeleton(move_only_skeleton const &) = delete;
	constexpr auto operator=(move_only_skeleton&&) -> move_only_skeleton& = default;
	constexpr auto operator=(move_only_skeleton const&) -> move_only_skeleton& = delete;
};

}

template <typename T>
struct std::hash<SHION_NAMESPACE::observer_ptr<T>> : std::hash<T*>
{
};

#endif /* SHION_TOOLS_TOOLS_H_ */
