#pragma once

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#  include <shion/common.hpp>
#endif


namespace SHION_NAMESPACE
{

namespace coro
{

}

namespace detail::coro
{

using namespace shion::coro;

template <typename T>
class promise_state_owner;

template <typename T>
class promise_state_accessor;

template <typename T>
using coroutine_handle_owner = promise_state_owner<std::coroutine_handle<T>>;

template <typename Reference, typename Value>
using promise_value_t = std::conditional_t<std::is_void_v<Value>, Reference, Value>;

#ifdef _WIN32
	#pragma warning(push)
	#pragma warning(disable: 4033)
#endif
template <typename T>
auto _make_dummy_coroutine() -> T
{
	using promise = std::coroutine_traits<T>::promise_type;
	if constexpr (!requires (promise p) { { p.initial_suspend() } -> std::convertible_to<std::suspend_always>; })
	{
		co_await std::suspend_always{};
	}
	SHION_ASSERT(false, "This coroutine should never be resumed, it's purpose is just to create a promise");
	std::unreachable();
	co_await std::suspend_never{}; // exists to create the frame
}
#ifdef _WIN32
	#pragma warning(pop)
#endif

/**
 * @brief Implementation details for internal use only.
 *
 * @attention This is only meant to be used by the library internally. Support will not be given regarding the facilities in this namespace.
 */
#ifdef _DOXYGEN_
/**
 * @brief Alias for either std or std::experimental depending on compiler and library. Used by coroutine implementation.
 *
 * @todo Remove and use std when all supported libraries have coroutines in it
 */
namespace std_coroutine {}
#else
#  ifdef STDCORO_EXPERIMENTAL_NAMESPACE
namespace std_coroutine = std::experimental;
#  else
namespace std_coroutine = std;
#  endif
#endif

template <typename T = void>
using coro_handle = std_coroutine::coroutine_handle<T>;

#ifndef _DOXYGEN_
/**
 * @brief Concept to check if a type has a useable `operator co_await()` member
 */
template <typename T>
concept has_co_await_member = requires (T expr) { expr.operator co_await(); };

/**
 * @brief Concept to check if a type has a useable overload of the free function `operator co_await(expr)`
 */
template <typename T>
concept has_free_co_await = requires (T expr) { operator co_await(expr); };

/**
 * @brief Concept to check if a type has useable `await_ready()`, `await_suspend()` and `await_resume()` member functions.
 */
template <typename T>
concept has_await_members = requires (T expr, std::coroutine_handle<> handle) { expr.await_ready(); expr.await_suspend(handle); expr.await_resume(); };

/**
 * @brief Mimics the compiler's behavior of using co_await. That is, it returns whichever works first, in order : `expr.operator co_await();` > `operator co_await(expr)` > `expr`
 */
template <typename T>
requires (has_co_await_member<T>)
decltype(auto) co_await_resolve(T&& expr) noexcept(noexcept(expr.operator co_await())) {
	decltype(auto) awaiter = expr.operator co_await();
	return awaiter;
}

/**
 * @brief Mimics the compiler's behavior of using co_await. That is, it returns whichever works first, in order : `expr.operator co_await();` > `operator co_await(expr)` > `expr`
 */
template <typename T>
requires (!has_co_await_member<T> && has_free_co_await<T>)
decltype(auto) co_await_resolve(T&& expr) noexcept(noexcept(operator co_await(expr))) {
	decltype(auto) awaiter = operator co_await(static_cast<T&&>(expr));
	return awaiter;
}

/**
 * @brief Mimics the compiler's behavior of using co_await. That is, it returns whichever works first, in order : `expr.operator co_await();` > `operator co_await(expr)` > `expr`
 */
template <typename T>
requires (!has_co_await_member<T> && !has_free_co_await<T>)
decltype(auto) co_await_resolve(T&& expr) noexcept {
	return static_cast<T&&>(expr);
}

#else
/**
 * @brief Concept to check if a type has a useable `operator co_await()` member
 *
 * @note This is actually a C++20 concept but Doxygen doesn't do well with them
 */
template <typename T>
bool has_co_await_member;

/**
 * @brief Concept to check if a type has a useable overload of the free function `operator co_await(expr)`
 *
 * @note This is actually a C++20 concept but Doxygen doesn't do well with them
 */
template <typename T>
bool has_free_co_await;

/**
 * @brief Concept to check if a type has useable `await_ready()`, `await_suspend()` and `await_resume()` member functions.
 *
 * @note This is actually a C++20 concept but Doxygen doesn't do well with them
 */
template <typename T>
bool has_await_members;

/**
 * @brief Mimics the compiler's behavior of using co_await. That is, it returns whichever works first, in order : `expr.operator co_await();` > `operator co_await(expr)` > `expr`
 *
 * This function is conditionally noexcept, if the returned expression also is.
 */
decltype(auto) co_await_resolve(auto&& expr) {}
#endif

/**
 * @brief Convenience alias for the result of a certain awaitable's await_resume.
 */
template <typename T>
using awaitable_result = decltype(co_await_resolve(std::declval<T>()).await_resume());

}

namespace coro
{


SHION_EXPORT template <typename T>
void destroy(detail::coro::coro_handle<T>& handle)
{
	if (!handle)
		return;
	
	debug_print("destroying {:p}", handle.address());
	std::exchange(handle, nullptr).destroy();
}

SHION_EXPORT template <typename T>
void destroy(detail::coro::coro_handle<T>&& handle)
{
	if (!handle)
		return;
	
	debug_print("destroying {:p}", handle.address());
	std::exchange(handle, nullptr).destroy();
}

template <typename Controller>
class suspend_and_continue
{
public:
	constexpr suspend_and_continue() = default;

	constexpr suspend_and_continue(Controller* handler) noexcept :
		_self(handler)
	{
	}
	
	constexpr ~suspend_and_continue()
	{
		if (!_self)
			return;
		
		if (auto awaiter = _self->release_awaiter())
		{
			awaiter.resume(); // terminates if it throws, intended
		}
	}

	constexpr static bool await_ready() noexcept { return false; }
	constexpr auto        await_suspend(detail::coro::coro_handle<>) noexcept -> detail::coro::coro_handle<>
	{
		if (auto controller = std::exchange(_self, nullptr))
		{
			auto awaiter = controller->release_awaiter();
			if (awaiter != nullptr)
			{
				return awaiter;
			}
		}
		return std::noop_coroutine();
	}
	constexpr static void await_resume() noexcept {}
	constexpr static void finalize() noexcept {}

protected:
	Controller* _self   = nullptr;
};

template <typename Controller>
class final_suspend_and_continue : public suspend_and_continue<Controller>
{
public:
	constexpr auto        await_suspend(detail::coro::coro_handle<> self_coroutine) noexcept -> detail::coro::coro_handle<>
	{
		if (auto controller = std::exchange(this->_self, nullptr))
		{
			on_scope_exit cleanup = [controller, &self_coroutine]() {
				debug_print("final_suspend abandoning {:p}", (void*)controller);
				if (controller->abandon(true))
				{
					debug_print("final_suspend destroying {:p}", (void*)controller);
					destroy(self_coroutine);
				}
			};

			auto awaiter = controller->release_awaiter();
			if (awaiter != nullptr)
			{
				return awaiter;
			}
		}
		return std::noop_coroutine();
	}
};

}

}
