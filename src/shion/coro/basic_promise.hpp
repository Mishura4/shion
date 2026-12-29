//
// Created by miuna on 3/31/2026.
//

#ifndef SHION_BASIC_PROMISE_HPP_
#define SHION_BASIC_PROMISE_HPP_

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

namespace coro
{

SHION_EXPORT template <typename Controller, typename Return, typename YieldRef>
struct promise_state : detail::coro::promise_carry_layer<Controller, Return, YieldRef>
{
};

template <typename Controller, typename Yield>
requires (!std::is_void_v<Yield>)
struct promise_state<Controller, void, Yield> : detail::coro::promise_carry_layer<Controller, void, Yield>
{
private:
	using carry_layer = detail::coro::promise_carry_layer<Controller, void, Yield>;

public:
	constexpr auto get_value() & -> decltype(auto)
		requires requires (carry_layer& s) { s.get_carry(); }
	{
		return this->get_carry();
	}
	
	constexpr auto get_value() const& -> decltype(auto)
		requires requires (carry_layer const& s) { s.get_carry(); }
	{
		return this->get_carry();
	}
	
	constexpr auto get_value() && -> decltype(auto)
		requires requires (carry_layer&& s) { std::move(s).get_carry(); }
	{
		return std::move(*this).get_carry();
	}
	
	constexpr auto get_value() const&& -> decltype(auto)
		requires requires (carry_layer const&& s) { std::move(s).get_carry(); }
	{
		return std::move(*this).get_carry();
	}
};

SHION_EXPORT template <typename Controller, typename Ref, typename Value, typename YieldRef = void, typename YieldValue = void>
class basic_coro_promise;

SHION_EXPORT template <typename Controller, typename Value, typename Carry, template <typename> typename StateHolder = std::in_place_type_t>
struct basic_promise;

template <typename Controller, typename Value, typename Carry, template <typename> typename StateHolder>
struct basic_promise : protected StateHolder<promise_state<Controller, Value, Carry>>
{
public:
	using promise_state_type = promise_state<Controller, Value, Carry>;

protected:
	using accessor = StateHolder<promise_state<Controller, Value, Carry>>;
	using propagate_accessor = detail::coro::propagate_accessor<accessor>;
	using value_storage = typename promise_state_type::value_storage;
	using carry_storage = typename promise_state_type::carry_storage;
	
	friend accessor;

public:
	using value_type = Value;
	using accessor::accessor;
	using accessor::get_promise_state;
	
	template <bool Resume = true>
	constexpr auto emplace_exception(std::exception_ptr ex) noexcept(noexcept(this->get_promise_state().template emplace_exception<Resume>(std::move(ex)).finalize()))
	{
		auto handle = this->get_promise_state().template emplace_exception<Resume>(std::move(ex));
		// handle.finalize();
		return handle;
	}

	template <bool Resume = true, typename... Args>
	constexpr auto emplace_value(Args&&... args) noexcept(noexcept(this->get_promise_state().template emplace_value<Resume, Args...>(std::declval<Args>()...).finalize()))
		requires (std::constructible_from<value_storage, Args...>)
	{
		auto handle = this->get_promise_state().template emplace_value<Resume, Args...>(std::forward<Args>(args)...);
		// handle.finalize();
		return handle;
	}

	template <bool Resume = true, typename... Args>
	constexpr auto emplace_carry(Args&&... args) noexcept(noexcept(this->get_promise_state().template emplace_carry<Resume, Args...>(std::declval<Args>()...).finalize()))
		requires (std::constructible_from<carry_storage, Args...>)
	{
		auto handle = this->get_promise_state().template emplace_carry<Resume, Args...>(std::forward<Args>(args)...);
		// handle.finalize();
		return handle;
	}
	
	template <typename Cast = propagate_accessor, typename Self>
	constexpr auto get_awaitable(this Self&& self) -> decltype(auto)
	{
		using me = std::remove_cvref_t<Self>;
		using awaitable_type = typename std::remove_cvref_t<Self>::awaitable;
		if constexpr (requires (Controller controller, basic_promise self)
		{
			{ controller.template spawn_awaitable<awaitable_type>(static_cast<Cast>(self)) } -> std::destructible;
		})
		{
			auto& state = std::forward<Self>(self).get_promise_state();
			return state.template spawn_awaitable<awaitable_type>(static_cast<Cast>(self));
		}
		else
		{
			return typename std::remove_cvref_t<Self>::awaitable{ std::forward<Self>(self)};
		}
	}
};

}

}

#endif
