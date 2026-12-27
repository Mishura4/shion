#pragma once

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#  include <iostream>
#  include <mutex>
#  include <utility>
#  include <type_traits>
#  include <functional>
#  include <atomic>
#  include <cstddef>
#  include <variant>
#  include <optional>
#  include <exception>
#  include <condition_variable>

#  include <shion/coro/coro.hpp>
#  include <shion/coro/promise.hpp>
#  include <shion/common.hpp>
#endif

namespace SHION_NAMESPACE {

namespace detail::coro
{

struct awaitable_dummy
{
	int *promise_dummy = nullptr;
};

}

namespace detail::coro
{

template <typename T, bool = requires { requires std::is_void<typename T::reference>::value; }>
struct promise_reference_helper
{
	using type = typename T::reference;
};

template <typename T>
struct promise_reference_helper<T, false>
{
	using type = std::add_lvalue_reference_t<typename T::value_type>;
};

template <typename T, bool = requires { requires std::is_void<typename T::rvalue_reference>::value; }>
struct promise_rvalue_reference_helper
{
	using type = typename T::rvalue_reference;
};

template <typename T>
struct promise_rvalue_reference_helper<T, false>
{
	using type = std::add_rvalue_reference_t<typename T::value_type>;
};

template <typename T, bool = requires { requires std::is_void<typename T::const_reference>::value; }>
struct promise_const_reference_helper
{
	using type = typename T::const_reference;
};

template <typename T>
struct promise_const_reference_helper<T, false>
{
	using type = std::add_lvalue_reference_t<std::add_const_t<typename T::value_type>>;
};

template <typename T, bool = requires { requires std::is_void<typename T::const_rvalue_reference>::value; }>
struct promise_const_rvalue_reference_helper
{
	using type = typename T::const_rvalue_reference;
};

template <typename T>
struct promise_const_rvalue_reference_helper<T, false>
{
	using type = std::add_rvalue_reference_t<typename T::value_type>;
};

}

namespace coro
{

SHION_EXPORT template <typename T>
struct promise_traits;

template <typename>
struct promise_traits {};

template <typename T>
requires (!std::is_void<typename T::value_type>::value)
struct promise_traits<T>
{
	using value_type = std::is_void<typename T::value_type>::value;
	using reference = detail::coro::promise_reference_helper<T>::type;
	using const_reference = detail::coro::promise_const_reference_helper<T>::type;
	using rvalue_reference = detail::coro::promise_rvalue_reference_helper<T>::type;
	using const_rvalue_reference = detail::coro::promise_const_rvalue_reference_helper<T>::type;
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

template <typename Ref, typename Value>
class co_awaitable : public basic_coroutine<Ref, basic_coro_promise<detail::coro::simple_continuation_controller, Ref, Value>>
{
private:
	using base = basic_coroutine<Ref, basic_coro_promise<detail::coro::simple_continuation_controller, Ref, Value>>;
	
public:
	using base::base;
	using base::operator=;
};

static_assert(std::same_as<co_awaitable<int>::reference, int&>);

}

}
