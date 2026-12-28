#pragma once

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#include "coro.hpp"
#include "awaitable.hpp"

#include <utility>
#include <type_traits>
#include <functional>
#include <atomic>
#include <cstddef>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

SHION_EXPORT template <typename Reference, typename Value>
class async_coro_promise : public basic_coro_promise<detail::coro::atomic_continuation_controller, Reference, Value>
{
	using base = basic_coro_promise<detail::coro::atomic_continuation_controller, Reference, Value>;

public:
	using awaitable = async<Reference, Value>;
	
	using base::base;
	using base::operator=;

	constexpr static auto initial_suspend() -> std::suspend_never { return {}; }
};

}

namespace detail::coro
{

template <typename Reference, typename Value>
using async_value_t = std::conditional_t<std::is_void_v<Value>, Reference, Value>;

template <typename Value>
using async_state = detail::coro::promise_state<detail::coro::atomic_continuation_controller, Value, void>;

template <typename Value>
using async_state_owner = async_coro_promise<Value, void>;

template <typename T>
class async_callback : promise_state_owner<std::coroutine_handle<async_coro_promise<T, void>>>
{
private:
	using handle_type = std::coroutine_handle<async_coro_promise<T, void>>;
	using base = promise_state_owner<handle_type>;

public:
	using signature = void(T);
	using base::base;

	template <std::convertible_to<T> U>
	void operator()(U&& value) const
	{
		this->get_promise_state().emplace_value(std::forward<U>(value));
	}
};

template <>
class async_callback<void> : promise_state_owner<std::coroutine_handle<async_coro_promise<void, void>>>
{
private:
	using handle_type = std::coroutine_handle<async_coro_promise<void, void>>;
	using base = promise_state_owner<handle_type>;

public:
	using signature = void();
	using base::base;

	void operator()() const
	{
		this->get_promise_state().emplace_value();
	}
};

template <typename T>
using callback_signature_t = typename async_callback<T>::signature;

}

namespace coro
{

SHION_EXPORT struct async_dummy
{
	int* dummy_shared_state = nullptr;
};

/**
 * @class async async.h coro/async.h
 * @brief A co_await-able object handling an async operation in conjunction with the caller.
 *
 * This type can be used as a coroutine or as a wrapper for an asynchronous function. In both cases the operation will start immediately and can be awaited later to retrive the result.
 */
template <typename Reference, typename Value>
class async : public basic_coroutine<
	Reference, async_coro_promise<detail::coro::async_value_t<Reference, Value>, void>
>
{
	using base = basic_coroutine<Reference, async_coro_promise<detail::coro::async_value_t<Reference, Value>, void>>;
	using value_t = detail::coro::async_value_t<Reference, Value>;
	using callback_signature = detail::coro::callback_signature_t<value_t>;

	using base::base;

public:
	using typename base::promise_type;
	
	async() = default;
	async(const async&) = delete;
	async(async&&) = default;
	~async() = default;
	
	auto operator=(const async&) -> async& = delete;
	auto operator=(async&&) -> async& = default;

private:
	struct _get_promise
	{
		std::coroutine_handle<promise_type> _handle;
		
		constexpr static bool await_ready() { return false; }

		constexpr auto await_suspend(std::coroutine_handle<promise_type> handle) noexcept
		{
			_handle = handle;
			return handle;
		}

		constexpr auto await_resume() noexcept
		{
			return _handle;
		}
	};

#ifdef _WIN32
	#pragma warning(push)
	#pragma warning(disable: 4033)
#endif
	static auto _build() -> async
	{
		co_await std::suspend_always{};
		unreachable();
	}
#ifdef _WIN32
	#pragma warning(pop)
#endif

public:
	/**
	 * @brief Construct an async object wrapping an object method, the call is made immediately by forwarding to <a href="https://en.cppreference.com/w/cpp/utility/functional/invoke">std::invoke</a> and can be awaited later to retrieve the result.
	 *
	 * @param obj The object to call the method on
	 * @param fun The method of the object to call. Its last parameter must be a callback taking a parameter of type R
	 * @param args Parameters to pass to the method, excluding the callback
	 */
	template <typename Obj, typename Fun, typename... Args>
#ifndef _DOXYGEN_
	requires std::invocable<Fun, Obj, Args..., callback_signature>
#endif
	explicit async(Obj &&obj, Fun &&fun, Args&&... args) : async{ _build() }
	{
		std::invoke(
			std::forward<Fun>(fun),
			std::forward<Obj>(obj),
			std::forward<Args>(args)...,
			detail::coro::async_callback<value_t>{ this->get_coroutine_handle() }
		);
	}

	/**
	 * @brief Construct an async object wrapping an invokeable object, the call is made immediately by forwarding to <a href="https://en.cppreference.com/w/cpp/utility/functional/invoke">std::invoke</a> and can be awaited later to retrieve the result.
	 *
	 * @param fun The object to call using <a href="https://en.cppreference.com/w/cpp/utility/functional/invoke">std::invoke</a>. Its last parameter must be a callable taking a parameter of type R
	 * @param args Parameters to pass to the object, excluding the callback
	 */
	template <typename Fun, typename... Args>
#ifndef _DOXYGEN_
	requires std::invocable<Fun, Args..., callback_signature>
#endif
	explicit async(Fun &&fun, Args&&... args) : async{ _build() }
	{
		std::invoke(
			std::forward<Fun>(fun),
			std::forward<Args>(args)...,
			detail::coro::async_callback<value_t>{ this->get_coroutine_handle() }
		);
	}
};

static_assert(is_placeholder_for<async<>, async_dummy>);

}

} // namespace shion
