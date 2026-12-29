//
// Created by miuna on 3/31/2026.
//

#ifndef SHION_PROMISE_HPP_
#define SHION_PROMISE_HPP_

#if !SHION_BUILDING_MODULES
#include <climits>

#include <shion/coro/detail/_simple_promise.hpp>
#include <shion/coro/detail/_async_promise.hpp>
#include <shion/coro/detail/_shared_promise.hpp>

#include <type_traits>
#include <concepts>
#include <print>
#include <syncstream>
#endif

namespace SHION_NAMESPACE
{

namespace detail::coro
{

template <typename Reference, typename Promise>
class promise_coroutine : protected basic_coroutine<Reference, Promise>
{
	using base = basic_coroutine<Reference, Promise>;

protected:
	bool _awaitable_retrieved = false;

	void _discard()
	{
		if (!this->is_valid_state())
			return;

		if (_awaitable_retrieved)
		{
			this->get_promise_state().emplace_exception(std::make_exception_ptr(task_cancelled_exception("Promise was discarded")));
		}
		else
		{
			// Simulate final_suspend. The promise will then be cleaned up in ~promise_state_owner
			this->get_promise_state().abandon(true);
		}
	}

public:
	using base::base;
	
	constexpr explicit promise_coroutine(empty) noexcept {}

	constexpr promise_coroutine(promise_coroutine&&) = default;
	constexpr promise_coroutine(promise_coroutine const&) = delete;
	constexpr ~promise_coroutine()
	{
		_discard();
	}

	constexpr promise_coroutine& operator=(promise_coroutine&& other) noexcept
	{
		_discard();
		static_cast<base&>(*this) = std::move(other);
		return *this;
	}

	constexpr promise_coroutine& operator=(promise_coroutine const&) = delete;

	promise_coroutine() : promise_coroutine(detail::coro::_make_dummy_coroutine<base>())
	{
	}

	void set_value(Reference v)
	{
		this->emplace_value(std::forward<Reference>(v));
	}

	template <typename... Args>
	requires (std::constructible_from<Reference, Args...>)
	void emplace_value(Args&&... args)
	{
		this->get_promise_state().emplace_value(std::forward<Args>(args)...);
	}
};

}

namespace coro
{

SHION_EXPORT template <typename Value>
class promise : public detail::coro::promise_coroutine<Value, async_coro_promise<Value>>
{
	using base = detail::coro::promise_coroutine<Value, async_coro_promise<Value>>;

protected:
	promise(base&& dummy) : base(std::move(dummy)) {}

public:
	using awaitable = async<Value, void>;
	using base::base;

	auto get_awaitable()
	{
		on_scope_exit on_exit = [this]() { this->_awaitable_retrieved = true; };
		return awaitable(this->get_coroutine_handle());
	}
};

static_assert(std::movable<promise<int>>);

SHION_EXPORT template <typename Value, typename Allocator>
class shared_promise : public detail::coro::promise_coroutine<Value, detail::coro::task_promise<Value, void, Allocator>>
{
	using base = detail::coro::promise_coroutine<Value, detail::coro::task_promise<Value, void, Allocator>>;

protected:
	shared_promise(base&& dummy) : base(std::move(dummy)) {}

public:
	using awaitable = task<Value, void, Allocator>;
	using base::base;

	auto get_awaitable()
	{
		on_scope_exit on_exit = [this]() { this->_awaitable_retrieved = true; };
		return awaitable(this->get_coroutine_handle());
	}
};

}

}

#endif
