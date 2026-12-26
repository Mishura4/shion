#ifndef SHION_META_TYPE_TRAITS_H_
#define SHION_META_TYPE_TRAITS_H_

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#	include <concepts>
#	include <type_traits>
#	include <optional>

#	include <shion/common/types.hpp>
#endif

namespace SHION_NAMESPACE
{

SHION_EXPORT template <typename T, template<typename ...> class Of>
inline constexpr bool is_specialization_v = false;

template <typename T, template<typename ...> class Of>
inline constexpr bool is_specialization_v<const T, Of> = is_specialization_v<T, Of>;

template <template<typename ...> class Of, typename ...Ts>
inline constexpr bool is_specialization_v<Of<Ts...>, Of> = true;

SHION_EXPORT template <typename T, template<typename ...> class Of>
using is_specialization_of = std::bool_constant<is_specialization_v<T, Of>>;

SHION_EXPORT template <typename T>
inline constexpr bool is_optional = false;

template <typename T>
inline constexpr bool is_optional<std::optional<T>> = true;

SHION_EXPORT enum class value_type {
	value,
	const_value,
	lvalue_reference,
	const_lvalue_reference,
	rvalue_reference,
	const_rvalue_reference
};

SHION_EXPORT template <value_type>
inline constexpr bool is_reference_type = false;

template <>
inline constexpr bool is_reference_type<value_type::lvalue_reference> = true;

template <>
inline constexpr bool is_reference_type<value_type::const_lvalue_reference> = true;

template <>
inline constexpr bool is_reference_type<value_type::rvalue_reference> = true;

template <>
inline constexpr bool is_reference_type<value_type::const_rvalue_reference> = true;

SHION_EXPORT template <value_type>
inline constexpr bool is_value_type = false;

template <>
inline constexpr bool is_value_type<value_type::value> = true;

template <>
inline constexpr bool is_value_type<value_type::const_value> = true;

SHION_EXPORT template <value_type>
inline constexpr bool is_lvalue_reference_type = false;

template <>
inline constexpr bool is_lvalue_reference_type<value_type::lvalue_reference> = true;

template <>
inline constexpr bool is_lvalue_reference_type<value_type::const_lvalue_reference> = true;

SHION_EXPORT template <value_type>
inline constexpr bool is_rvalue_reference_type = false;

template <>
inline constexpr bool is_rvalue_reference_type<value_type::rvalue_reference> = true;

template <>
inline constexpr bool is_lvalue_reference_type<value_type::const_rvalue_reference> = true;

SHION_EXPORT template <value_type>
inline constexpr bool is_const_type = false;

template <>
inline constexpr bool is_const_type<value_type::const_value> = true;

SHION_EXPORT template <value_type Type>
decltype(auto) forward_like_type(auto& value) noexcept {
	using provided_t = decltype(value);
	using value_t = std::remove_reference_t<provided_t>;
	using stripped_t = std::remove_const_t<value_t>;

	if constexpr (is_value_type<Type> || is_rvalue_reference_type<Type>) {
		if constexpr (is_const_type<Type>) {
			return static_cast<std::add_rvalue_reference_t<std::add_const_t<stripped_t>>>(value);
		} else {
			return static_cast<std::add_rvalue_reference_t<stripped_t>>(value);
		}
	} else {
		static_assert(is_lvalue_reference_type<Type>);
		if constexpr (is_const_type<Type>) {
			return static_cast<std::add_lvalue_reference_t<std::add_const_t<stripped_t>>>(value);
		} else {
			return static_cast<std::add_lvalue_reference_t<stripped_t>>(value);
		}
	}
}

SHION_EXPORT template <typename T>
inline constexpr bool is_copyable = std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>;

SHION_EXPORT template <typename T>
inline constexpr bool is_moveable = std::is_move_constructible_v<T> && std::is_move_assignable_v<T>;

SHION_EXPORT template <typename T>
inline constexpr bool is_nothrow_copyable = std::is_nothrow_copy_constructible_v<T> && std::is_nothrow_copy_assignable_v<T>;

SHION_EXPORT template <typename T>
inline constexpr bool is_nothrow_moveable = std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>;

SHION_EXPORT template <typename T, typename U>
inline constexpr bool is_placeholder_for = alignof(T) == alignof(U) && sizeof(T) == sizeof(U);

SHION_EXPORT template <typename T>
inline constexpr bool is_allocator_v = requires { typename std::allocator_traits<T>::allocator_type; };

#if defined(__cpp_lib_is_implicit_lifetime) and (__cpp_lib_is_implicit_lifetime >= 202302L)
SHION_EXPORT using std::is_implicit_lifetime_v;
#elif SHION_HAS_BUILTIN(__builtin_is_implicit_lifetime)
SHION_EXPORT template <typename T>
inline constexpr bool is_implicit_lifetime_v = __builtin_is_implicit_lifetime(T);
#else
// We cannot do this without compiler builtins. But we can approximate, maybe.
// The important part is we don't want false positives.
// False negatives are okay, just a missed optimization.

SHION_EXPORT template <typename T>
inline constexpr bool is_implicit_lifetime_v = false;

template <typename T>
requires (std::is_scalar_v<T>)
inline constexpr bool is_implicit_lifetime_v<T> = true;

template <typename T>
requires (std::is_array_v<T>)
inline constexpr bool is_implicit_lifetime_v<T> = true;

template <typename T>
requires (std::is_class_v<T>)
inline constexpr bool is_implicit_lifetime_v<T> = 
	(std::is_aggregate_v<T> && std::is_trivially_destructible_v<T>)
	|| (std::is_trivially_destructible_v<T> && std::is_trivially_constructible_v<T>);

namespace detail
{
	
struct user_declared_destructor {
	~user_declared_destructor() = default;
};
struct user_provided_destructor {
	constexpr ~user_provided_destructor() {}
};
struct not_trivially_constructible {
	constexpr not_trivially_constructible() {}
};

enum class enum_class {};
enum enum_test {};

struct incomplete;

}

// Taken from https://github.com/llvm/llvm-project/pull/101807/files
static_assert(is_implicit_lifetime_v<decltype(nullptr)>);
static_assert(!is_implicit_lifetime_v<void>);
static_assert(!is_implicit_lifetime_v<const void>);
static_assert(!is_implicit_lifetime_v<volatile void>);
static_assert(is_implicit_lifetime_v<int>);
static_assert(!is_implicit_lifetime_v<int&>);
static_assert(!is_implicit_lifetime_v<int&&>);
static_assert(is_implicit_lifetime_v<float>);
static_assert(is_implicit_lifetime_v<double>);
static_assert(is_implicit_lifetime_v<long double>);
static_assert(is_implicit_lifetime_v<int*>);
static_assert(is_implicit_lifetime_v<int[]>);
static_assert(is_implicit_lifetime_v<int[5]>);
static_assert(is_implicit_lifetime_v<detail::enum_test>);
static_assert(is_implicit_lifetime_v<detail::enum_class>);
static_assert(is_implicit_lifetime_v<detail::user_declared_destructor>);
static_assert(!is_implicit_lifetime_v<detail::user_provided_destructor>);
static_assert(!is_implicit_lifetime_v<detail::not_trivially_constructible>);
static_assert(!is_implicit_lifetime_v<int()>);
static_assert(is_implicit_lifetime_v<int(*)()>);
static_assert(is_implicit_lifetime_v<int detail::user_declared_destructor::*>);
static_assert(is_implicit_lifetime_v<int (detail::user_declared_destructor::*)()>);
  //static_assert(!is_implicit_lifetime_v<detail::incomplete>);
  // expected-error@-1 {{incomplete type 'IncompleteStruct' used in type trait expression}}
  static_assert(is_implicit_lifetime_v<detail::incomplete[]>);
  static_assert(is_implicit_lifetime_v<detail::incomplete[5]>);
// Good enough?
#endif

SHION_EXPORT template <typename T>
concept implicit_lifetime_type = is_implicit_lifetime_v<T>;

SHION_EXPORT template <typename T>
struct tuple_size {};

SHION_EXPORT template <size_t I, typename T>
struct tuple_element {};

SHION_EXPORT template <typename T>
struct tuple_size_selector // Workaround msvc struggling to export std::tuple_size partial specialization
{
	using type = std::tuple_size<T>;
};

SHION_EXPORT template <size_t I, typename T>
struct tuple_element_selector // Workaround msvc struggling to export std::tuple_size partial specialization
{
	using type = std::tuple_element<I, T>;
};

SHION_EXPORT template <typename From, typename To>
concept explicitly_convertible_to = requires (From&& t) { static_cast<std::add_rvalue_reference_t<To>>(std::forward<From>(t)); };

SHION_EXPORT template <typename T>
concept tuple_like = requires { tuple_size_selector<T>::type::value; };

SHION_EXPORT template <typename T>
concept tuple_range = std::ranges::range<T> && tuple_like<T>;

SHION_EXPORT template <typename T, typename Value = typename std::iterator_traits<decltype(std::declval<T>().begin())>::value_type>
concept pushable_container =
	requires (T cont, Value value) { cont.push_back(std::forward<Value>(value)); }
	|| requires (T cont, Value value) { cont.push(std::forward<Value>(value)); };

SHION_EXPORT template <typename T, typename Value = typename std::iterator_traits<decltype(std::declval<T>().begin())>::value_type>
concept emplaceable_container =
	requires (T cont, Value value) { cont.emplace_back(std::forward<Value>(value)); }
	|| requires (T cont, Value value) { cont.emplace(std::forward<Value>(value)); };

SHION_EXPORT template <typename T>
concept resizable_container = requires (T range) { range.resize(1); };

SHION_EXPORT template <typename T>
concept reservable_container = requires (T range) { range.reserve(1); };

SHION_EXPORT template <typename T>
concept dynamic_size_container =
	resizable_container<T>
	|| pushable_container<T>
	|| emplaceable_container<T>;

SHION_EXPORT template <typename T>
concept appendable_range = std::ranges::range<T> && dynamic_size_container<T>;

namespace detail
{

template <typename T>
concept boolean_testable_impl = std::convertible_to<T, bool>;

}

SHION_EXPORT template <typename T>
concept boolean_testable = detail::boolean_testable_impl<T> && requires (T&& t)
{
	{ !std::forward<T>(t) } -> detail::boolean_testable_impl;
};

SHION_EXPORT template <typename T>
concept referenceable = !std::same_as<std::remove_cv_t<T>, void>;

SHION_EXPORT template <typename T, typename U>
concept weakly_equality_comparable_with = requires (const std::remove_reference_t<T>& t, const std::remove_reference_t<U>& u)
{
	{ t == u } -> boolean_testable;
	{ t != u } -> boolean_testable;
	{ u == t } -> boolean_testable;
	{ u != t } -> boolean_testable;
};

SHION_EXPORT template <typename T>
concept weakly_equality_comparable = weakly_equality_comparable_with<T, T>;

/**
 * @brief Watered-down version of https://cppreference.com/cpp/concepts#Equality_preservation
 * 
 * @details We cannot check that == does actually preserve the values of the objects,
 * but we can assume that it does if `a = b`, `a == b`, and `a = std::move(b)` are all valid expressions.
 */
SHION_EXPORT template <typename T>
concept weakly_equality_preserving = weakly_equality_comparable<T> && std::copyable<T> && std::movable<T>;

/**
 * @brief Watered-down version of https://cppreference.com/cpp/iterator/is-integer-like
 * 
 * @details Mainly missing the requirement that T{} == 0, because we can't check in the concept without
 * requiring that to be a constant expression, which is not always the case for user-defined types.
 * 
 * Also missing:
 * - `static_cast<bool>(T)` is equivalent to `(T != 0)`
 * - type can represent 2^N consecutive integers
 * because we can't check those due to language limitations.
 */
SHION_EXPORT template <typename T>
concept integer_like =
	std::integral<T> ||
	(
		std::is_class_v<T> &&
		std::constructible_from<T> &&
		boolean_testable<T> &&
		std::regular<T> &&
		std::three_way_comparable<std::strong_ordering>
	);
}

#endif
