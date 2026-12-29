//
// Created by miuna on 3/31/2026.
//

#ifndef SHION_SIMPLE_PROMISE_HPP_
#define SHION_SIMPLE_PROMISE_HPP_

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#include <type_traits>
#include <bit>
#include <list>
#include <coroutine>

#include <shion/meta/macros.hpp>
#include <shion/common.hpp>
#include <shion/common/detail.hpp>
#include <shion/meta/type_traits.hpp>
#include <shion/utility/optional.hpp>
#include <shion/coro/coro_common.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace detail::coro
{

struct inert_controller
{
	constexpr static auto acquire_set_value(auto&&...) -> inert_controller { return {}; }
	constexpr static auto acquire_set_carry(auto&&...) -> inert_controller { return {}; }
	constexpr static void finalize() noexcept {}
	constexpr static bool await_ready() noexcept { return true; }
	constexpr static void await_suspend(std::coroutine_handle<>) noexcept {}
	constexpr static void await_resume() noexcept {}
};

class simple_continuation_controller
{
public:
	/**
	 * @brief Coroutine handle currently awaiting the completion of this promise.
	 */
	coro_handle<> awaiter = std::noop_coroutine();

public:
	/**
	 * @brief Construct a new promise, with empty result.
	 */
	constexpr simple_continuation_controller() = default;

	constexpr auto await(coro_handle<> suspended_coroutine) noexcept -> coro_handle<>
	{
		return std::exchange(awaiter, suspended_coroutine);
	}

	constexpr auto release_awaiter(coro_handle<> exchange = std::noop_coroutine()) noexcept -> coro::std_coroutine::coroutine_handle<>
	{
		return std::exchange(awaiter, exchange);
	}

	constexpr void mark_ready(bool notify)
	{
		if (notify)
			notify_awaiter();
	}

	static constexpr void mark_awaited()
	{
	}

	/**
	 * @brief Notify a currently awaiting coroutine that the result is ready.
	 */
	constexpr bool notify_awaiter() const
	{
		if (has_awaiter())
		{
			awaiter.resume();
			return true;
		}
		return false;
	}

	template <bool Resume = true>
	constexpr auto acquire_set_carry(auto&&...) noexcept
	{
		if constexpr (Resume)
			return suspend_and_continue{ this };
		else
			return inert_controller{};
	}

	template <bool Resume = true>
	constexpr auto acquire_set_value(auto&&...) noexcept
	{
		if constexpr (Resume)
			return suspend_and_continue{ this };
		else
			return inert_controller{};
	}

	constexpr bool has_awaiter() const noexcept
	{
		return awaiter != std::noop_coroutine();
	}

	static constexpr void grab() noexcept {}

	static constexpr bool abandon(bool is_final_suspend) noexcept
	{
		return !is_final_suspend;
	}

	static constexpr bool ready() noexcept
	{
		return true;
	}
};

} // namespace detail::coro

}

#endif // SHION_SIMPLE_PROMISE_HPP_
