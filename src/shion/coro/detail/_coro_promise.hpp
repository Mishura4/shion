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

namespace coro
{

template <typename Controller, typename Ref, typename Value, typename YieldRef, typename YieldValue>
class basic_coro_promise : public detail::coro::basic_coro_promise_yield<
	Controller, Ref, Value, YieldRef, YieldValue
>
{
private:
	using base = detail::coro::basic_coro_promise_yield<
		Controller, Ref, Value, YieldRef, YieldValue
	>;

public:
	using base::base;
	using base::get_promise_state;
	using typename base::value_type;
	using awaitable = coroutine<Ref, Value>;

protected:
	using base::get_awaitable;
};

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

template <typename Ref, typename PromiseAccessor>
class basic_awaitable : public basic_awaitable_impl<Ref, PromiseAccessor>
{
private:
	using base = basic_awaitable_impl<Ref, PromiseAccessor>;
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
class basic_awaitable<void, PromiseAccessor> : public basic_awaitable_impl<void, PromiseAccessor>
{
private:
	using base = basic_awaitable_impl<void, PromiseAccessor>;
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

template <typename Ref, typename Promise, template <typename> typename Owner>
class basic_coroutine : public basic_awaitable<Ref, Owner<Promise>>
{
private:
	using base = basic_awaitable<Ref, Owner<Promise>>;

public:
	using promise_type = Promise;
	using base::base;
	using owner = Owner<Promise>;
	
	basic_coroutine() = default;
	basic_coroutine(basic_coroutine&&) = default;
	basic_coroutine(basic_coroutine const&) = delete;

	basic_coroutine& operator=(basic_coroutine&&) = default;
	basic_coroutine& operator=(basic_coroutine const&) = delete;

	constexpr bool done() const noexcept
	{
		SHION_ASSERT(this->is_valid_state());
		return this->get_coroutine_handle().done();
	}
};

}

}

#endif // SHION_CORO_PROMISE_HPP_
