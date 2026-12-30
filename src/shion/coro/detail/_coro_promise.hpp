#ifndef SHION_CORO_PROMISE_HPP_
#define SHION_CORO_PROMISE_HPP_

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
#include <shion/coro/detail/_simple_promise.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

template <typename State>
using coro_inplace_promise = promise_state_accessor<std::in_place_type_t<State>>;

}

namespace detail::coro
{

template <typename Controller, typename Ref, typename Value, typename YieldRef, typename YieldValue>
class basic_coro_promise_base : public basic_promise<
	Controller,
	std::conditional_t<std::is_void_v<Value>, Ref, Value>,
	std::conditional_t<std::is_void_v<YieldValue>, YieldRef, YieldValue>,
	coro_inplace_promise
>
{
private:
	using base = basic_promise<
		Controller,
		std::conditional_t<std::is_void_v<Value>, Ref, Value>,
		std::conditional_t<std::is_void_v<YieldValue>, YieldRef, YieldValue>,
		coro_inplace_promise
	>;

	struct lazy_start : std::suspend_always
	{
		template <typename U>
		static void await_suspend(std::coroutine_handle<U> self) noexcept
		{
			self.promise().get_promise_state().release_awaiter(self);
		}
	};
	
public:
	using base::base;
	using base::get_promise_state;
	using typename base::value_type;
	using typename base::promise_state_type; // Expose this as public ; because coroutine stuff often needs it

	constexpr void unhandled_exception() noexcept
	{
		this->emplace_exception(std::current_exception());
	}

	static constexpr auto initial_suspend() noexcept -> lazy_start { return {}; }

	constexpr auto final_suspend() noexcept -> final_suspend_and_continue<Controller>
	{
		return final_suspend_and_continue<Controller>{ std::addressof(this->get_promise_state()) };
	}

	template <typename Self>
	constexpr auto get_return_object(this Self& self) noexcept
	{
		return typename Self::awaitable{ std::coroutine_handle<Self>::from_promise(self) };
	}
};

template <typename Controller, typename Ref, typename Value, typename YieldRef, typename YieldValue>
class basic_coro_promise_return : public basic_coro_promise_base<Controller, Ref, Value, YieldRef, YieldValue>
{
	using base = basic_coro_promise_base<Controller, Ref, Value, YieldRef, YieldValue>;

public:
	using base::base;
	using return_type = Ref;
	using return_reference = Ref;

	constexpr void return_value(Ref&& value) noexcept(noexcept(this->emplace_value(std::declval<Ref&&>())))
		requires (std::constructible_from<Ref, Ref&&>)
	{
		this->template emplace_value<false, Ref&&>(std::forward<Ref>(value));
	}

	constexpr void return_value(const Ref& value) noexcept(noexcept(this->emplace_value(std::declval<const Ref&>())))
		requires (!std::is_reference_v<Ref> && std::copy_constructible<Ref>)
	{
		this->template emplace_value<false, const Ref&>(value);
	}
};

template <typename Controller, typename Value, typename YieldRef, typename YieldValue>
class basic_coro_promise_return<Controller, void, Value, YieldRef, YieldValue> :
	public basic_coro_promise_base<Controller, void, Value, YieldRef, YieldValue>
{
	using base = basic_coro_promise_base<Controller, void, Value, YieldRef, YieldValue>;

public:
	using base::base;
	using return_type = void;
	using return_reference = void;
	
	constexpr void return_void() noexcept(noexcept(this->emplace_value()))
	{
		this->template emplace_value<false>();
	}
};

template <typename Controller, typename Ref, typename Value, typename YieldRef, typename YieldValue>
class basic_coro_promise_yield : public basic_coro_promise_return<Controller, Ref, Value, YieldRef, YieldValue>
{
	using base = basic_coro_promise_return<Controller, Ref, Value, YieldRef, YieldValue>;

public:
	using base::base;
	using yield_type = YieldRef;
	using yield_reference = yield_type;

	constexpr auto yield_value(YieldRef&& value) noexcept(noexcept(this->emplace_carry(std::declval<YieldRef&&>())))
		-> decltype(auto) requires (std::constructible_from<YieldRef, YieldRef&&>)
	{
		return this->template emplace_carry<true, YieldRef&&>(std::forward<YieldRef>(value));
	}

	constexpr auto yield_value(const YieldRef& value) noexcept(noexcept(this->emplace_carry(std::declval<const YieldRef&>())))
		-> decltype(auto) requires (!std::is_reference_v<YieldRef> && std::copy_constructible<YieldRef>)
	{
		return this->template emplace_carry<true, const YieldRef&>(value);
	}
};

template <typename Controller, typename Ref, typename Value, typename YieldValue>
class basic_coro_promise_yield<Controller, Ref, Value, void, YieldValue> :
	public basic_coro_promise_return<Controller, Ref, Value, void, YieldValue>
{
	using base = basic_coro_promise_return<Controller, Ref, Value, void, YieldValue>;

public:
	using base::base;
	using yield_type = void;
	using yield_reference = empty;

	constexpr auto yield_value(empty = {}) noexcept(noexcept(this->emplace_carry()))
		-> decltype(auto)
	{
		return this->template emplace_carry<true>();
	}
};

template <typename Controller, typename Ref, typename Value>
class basic_coro_promise_yield<Controller, Ref, Value, void, void> :
	public basic_coro_promise_return<Controller, Ref, Value, void, void>
{
	using base = basic_coro_promise_return<Controller, Ref, Value, void, void>;

public:
	using base::base;
};

}

}

#endif // SHION_CORO_PROMISE_HPP_
