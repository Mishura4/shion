//
// Created by miuna on 12/30/2026.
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

SHION_EXPORT template <typename Controller, typename Ref, typename Value, typename YieldRef = void, typename YieldValue = void>
class basic_coro_promise;

SHION_EXPORT template <typename Controller, typename Value, typename Carry, template <typename> typename StateHolder = std::in_place_type_t>
struct basic_promise : protected StateHolder<promise_state<Controller, Value, Carry>>
{
public:
	using promise_state_type = promise_state<Controller, Value, Carry>;

protected:
	using accessor = StateHolder<promise_state<Controller, Value, Carry>>;
	using propagate_accessor = detail::coro::propagate_accessor<accessor>;
	using default_awaitable = basic_awaitable<Value, StateHolder<promise_state_type>>;
	using value_storage = typename promise_state_type::value_storage;
	using carry_storage = typename promise_state_type::carry_storage;
	
	friend accessor;

public:
	using value_type = Value;
	using awaitable = default_awaitable;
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

namespace detail::coro
{


template <typename Ref, typename PromiseAccessor>
class basic_awaitable_impl : protected PromiseAccessor
{
protected:
	using state_holder = PromiseAccessor;
	using typename state_holder::promise_state_type;
	
public:
	using value_type = std::remove_cvref_t<Ref>;
	using reference = std::conditional_t<
		std::is_reference_v<Ref>, Ref, std::add_lvalue_reference_t<Ref>
	>;
	using const_reference = std::conditional_t<
		std::is_reference_v<Ref>, Ref, std::add_lvalue_reference_t<std::add_const_t<Ref>>
	>;
	using rvalue_reference = std::conditional_t<
		std::is_reference_v<Ref>, Ref, std::add_rvalue_reference_t<Ref>
	>;
	using const_rvalue_reference = std::conditional_t<
		std::is_reference_v<Ref>, Ref, std::add_rvalue_reference_t<std::add_const_t<Ref>>
	>;

	constexpr basic_awaitable_impl() noexcept = default;
	constexpr basic_awaitable_impl(const basic_awaitable_impl&) noexcept = default;
	constexpr basic_awaitable_impl(basic_awaitable_impl&&) noexcept = default;
	constexpr ~basic_awaitable_impl() = default;

	constexpr auto operator=(const basic_awaitable_impl&) noexcept -> basic_awaitable_impl& = default;
	constexpr auto operator=(basic_awaitable_impl&&) noexcept -> basic_awaitable_impl& = default;

	static constexpr bool is_nothrow_ready = noexcept(std::declval<state_holder&>().ready());
	static constexpr bool is_nothrow_suspend = is_nothrow_ready && noexcept(std::declval<state_holder&>().await(detail::coro::coro_handle{}));
	static constexpr bool is_nothrow_resume = false; // TODO

	explicit constexpr basic_awaitable_impl(state_holder&& accessor)
		noexcept(std::is_nothrow_constructible_v<state_holder, state_holder&&>) :
		state_holder(std::forward<state_holder>(accessor))
	{
	}

	constexpr bool valid() const noexcept
	{
		return state_holder::is_valid_state();
	}
	
	constexpr bool await_ready() const noexcept(is_nothrow_ready)
	{
		return state_holder::get_promise_state().ready();
	}
	
	template <typename Other>
	[[nodiscard]] constexpr auto await_suspend(std::coroutine_handle<Other> suspended_coroutine) noexcept(is_nothrow_suspend) -> decltype(auto)
	{
		return state_holder::get_promise_state().await(suspended_coroutine);
	}

protected:
	template <typename T>
	static constexpr auto _get_value(T&& state) noexcept(is_nothrow_resume) -> decltype(auto)
	{
		if constexpr (requires { state.get_value(std::forward<T>(state)); })
		{
			return state.get_value(std::forward<T>(state));
		}
		else
		{
			return std::forward<T>(state).get_value();
		}
	}

	template <typename T>
	static constexpr auto _get_exception(T&& state) noexcept(is_nothrow_resume) -> decltype(auto)
	{
		if constexpr (requires { state.get_exception(std::forward<T>(state)); })
		{
			return state.get_exception(std::forward<T>(state));
		}
		else
		{
			return std::forward<T>(state).get_exception();
		}
	}

	template <typename T>
	static constexpr auto _resume(T&& state) noexcept(is_nothrow_resume) -> decltype(auto)
	{
		if constexpr (!is_nothrow_resume)
		{
			if (state.has_exception())
			{
				std::rethrow_exception(_get_exception(std::forward<T>(state)));
			}
		}
		if constexpr (!std::is_void_v<Ref>)
		{
			return _get_value(std::forward<T>(state));
		}
	}
};

}

namespace coro
{

template <typename Ref, typename PromiseAccessor>
class basic_awaitable : public detail::coro::basic_awaitable_impl<Ref, PromiseAccessor>
{
private:
	using base = detail::coro::basic_awaitable_impl<Ref, PromiseAccessor>;
	using typename base::state_holder;
	template <typename T>
	using internal_reference = decltype(std::declval<T>().get_promise_state().get_value());

public:
	using base::base;
	using base::operator=;

	using typename base::reference;
	using typename base::const_reference;
	using typename base::rvalue_reference;
	using typename base::const_rvalue_reference;
	
	constexpr auto await_resume() & noexcept(base::is_nothrow_resume) -> reference
		requires (explicitly_convertible_to<internal_reference<state_holder&>, reference>)
	{
		return **this;
	}
	
	constexpr auto await_resume() const& noexcept(base::is_nothrow_resume) -> const_reference
		requires (explicitly_convertible_to<internal_reference<state_holder const&>, reference>)
	{
		return **this;
	}
	
	constexpr auto await_resume() && noexcept(base::is_nothrow_resume) -> rvalue_reference
		requires (explicitly_convertible_to<internal_reference<state_holder &&>, reference>)
	{
		return *std::move(*this);
	}
	
	constexpr auto await_resume() const&& noexcept(base::is_nothrow_resume) -> const_rvalue_reference
		requires (explicitly_convertible_to<internal_reference<state_holder const&&>, reference>)
	{
		return *std::move(*this);
	}

	constexpr auto get() & -> decltype(auto)
		requires (explicitly_convertible_to<internal_reference<state_holder&>, reference>)
	{
		SHION_ASSERT(this->valid());
		if (!this->await_ready())
			throw std::bad_optional_access();
		return await_resume();
	}

	constexpr auto get() const& -> decltype(auto)
		requires (explicitly_convertible_to<internal_reference<state_holder const&>, reference>)
	{
		SHION_ASSERT(this->valid());
		if (!this->await_ready())
			throw std::bad_optional_access();
		return await_resume();
	}

	constexpr auto get() && -> decltype(auto)
		requires (explicitly_convertible_to<internal_reference<state_holder &&>, reference>)
	{
		SHION_ASSERT(this->valid());
		if (!this->await_ready())
			throw std::bad_optional_access();
		return await_resume();
	}

	constexpr auto get() const&& -> decltype(auto)
		requires (explicitly_convertible_to<internal_reference<state_holder const&&>, reference>)
	{
		SHION_ASSERT(this->valid());
		if (!this->await_ready())
			throw std::bad_optional_access();
		return await_resume();
	}
	
	constexpr auto operator*() & noexcept(base::is_nothrow_resume) -> reference
		requires (explicitly_convertible_to<internal_reference<state_holder&>, reference>)
	{
		SHION_ASSERT(this->await_ready());
		return static_cast<reference>(this->_resume(this->state_holder::get_promise_state()));
	}
	
	constexpr auto operator*() const& noexcept(base::is_nothrow_resume) -> const_reference
		requires (explicitly_convertible_to<internal_reference<state_holder const&>, reference>)
	{
		SHION_ASSERT(this->await_ready());
		return static_cast<const_reference>(this->_resume(this->state_holder::get_promise_state()));
	}
	
	constexpr auto operator*() && noexcept(base::is_nothrow_resume) -> rvalue_reference
		requires (explicitly_convertible_to<internal_reference<state_holder &&>, reference>)
	{
		SHION_ASSERT(this->await_ready());
		return static_cast<rvalue_reference>(this->_resume(std::move(*this).state_accessor::get_promise_state()));
	}
	
	constexpr auto operator*() const&& noexcept(base::is_nothrow_resume) -> const_rvalue_reference
		requires (explicitly_convertible_to<internal_reference<state_holder const&&>, reference>)
	{
		SHION_ASSERT(this->await_ready());
		return static_cast<const_rvalue_reference>(this->_resume(std::move(*this).state_accessor::get_promise_state()));
	}
};

template <typename PromiseAccessor>
class basic_awaitable<void, PromiseAccessor> : public detail::coro::basic_awaitable_impl<void, PromiseAccessor>
{
private:
	using base = detail::coro::basic_awaitable_impl<void, PromiseAccessor>;
	using typename base::state_holder;
	template <typename T>
	using internal_reference = decltype(std::declval<T>().get_promise_state().get_value());

public:
	using base::base;
	using base::operator=;

	using typename base::reference;
	using typename base::const_reference;
	using typename base::rvalue_reference;
	using typename base::const_rvalue_reference;
	
	constexpr auto await_resume() const noexcept(base::is_nothrow_resume) -> void
	{
		this->_resume(this->state_holder::get_promise_state());
	}

	template <typename Other>
	[[nodiscard]] constexpr auto await_suspend(std::coroutine_handle<Other> suspended_coroutine) noexcept(base::is_nothrow_suspend) -> detail::coro::coro_handle<>
	{
		if (this->await_ready())
			return suspended_coroutine;
		
		if (auto suspend = base::await_suspend(suspended_coroutine); static_cast<bool>(suspend))
		{
			if constexpr (std::convertible_to<decltype(suspend), detail::coro::coro_handle<>>)
			{
				return suspend;
			}
			else
			{
				return std::noop_coroutine();
			}
		}
		else
		{
			return suspended_coroutine;
		}
	}

	constexpr auto get() const -> void
	{
		SHION_ASSERT(this->valid());
		if (!this->await_ready())
			throw std::bad_optional_access();
		return await_resume();
	}
};

}

}

#endif // SHION_SIMPLE_PROMISE_HPP_
