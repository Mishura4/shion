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
	Reference, async_coro_promise<detail::coro::promise_value_t<Reference, Value>, void>
>
{
	using base = basic_coroutine<Reference, async_coro_promise<detail::coro::promise_value_t<Reference, Value>, void>>;
	using value_t = detail::coro::promise_value_t<Reference, Value>;
	using callback_signature = typename detail::coro::async_callback<value_t>::signature;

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

	/**
	 * Workaround GCC bug on 16.2:
	 * ``` In file included from /home/miuna/.vs/shion/src/shion/coro/coro.ixx:45,
                 from /home/miuna/.vs/shion/src/shion/shion.ixx:17,
of module shion, imported at /home/miuna/.vs/shion/src/tests/async/async.cpp:32:
/home/miuna/.vs/shion/src/shion/coro/coro_common.hpp: In instantiation of ‘T shion::detail::coro::_make_dummy_coroutine@shion() [with T = shion::coro::async@shion<>]’:
/home/miuna/.vs/shion/src/shion/coro/async.hpp:106:95:   required from ‘shion::coro::async@shion<Reference, Value>::async(Fun&&, Args&& ...) [with Fun = shion::tests::async_void(test@shion.tests&)::<lambda(auto:1)>; Args = {}; Reference = void; Value = void]’
  106 |         explicit async(Fun &&fun, Args&&... args) : async{ detail::coro::_make_dummy_coroutine<async>() }
      |                                                            ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~^~
/home/miuna/.vs/shion/src/tests/async/async.cpp:43:3:   required from here
   43 |         }};
      |          ^
/home/miuna/.vs/shion/src/shion/coro/coro_common.hpp:52:1: error: redefinition of ‘struct shion::detail::coro::_ZN5shion6detail4coroW5shion21_make_dummy_coroutineINS_4coroS2_5asyncIvvEEEET_v.Frame’
   52 | }
      | ^
/home/miuna/.vs/shion/src/shion/coro/coro_common.hpp:52:1: error: trying to finish struct, but kicked out due to previous parse errors
```
	 */
	explicit async(std::in_place_t) : async{ detail::coro::_make_dummy_coroutine<async>() }
	{
	}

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
	explicit async(Obj &&obj, Fun &&fun, Args&&... args) : async{ std::in_place }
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
	explicit async(Fun &&fun, Args&&... args) : async{ std::in_place }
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
