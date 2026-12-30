//
// Created by miuna on 3/31/2026.
//

#ifndef SHION_PROMISE_STATE_HPP_
#define SHION_PROMISE_STATE_HPP_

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



using namespace SHION_NAMESPACE::coro;

template <typename Controller, typename Value, typename Carry>
struct promise_state_base : public Controller, public basic_result<shion::storage<Value>, shion::storage<Carry>>
{
	using result_type = basic_result<shion::storage<Value>, shion::storage<Carry>>;
	using value_storage = shion::storage<Value>;
	using carry_storage = shion::storage<Carry>;

	using result_type::empty;
	
	template <bool Resume = true>
	constexpr auto emplace_exception(std::exception_ptr ex)
	{
		if constexpr (requires { this->template acquire_set_exception<Resume>(*this); })
		{
			auto handle = this->template acquire_set_exception<Resume>(*this);
			this->result_type::set_exception(std::move(ex));
			return handle;
		}
		else
		{
			auto handle = this->template acquire_set_value<Resume>(*this);
			this->result_type::set_exception(std::move(ex));
			return handle;
		}
	}
	
	constexpr bool ready() const noexcept
	{
		return Controller::ready() && !this->empty();
	}
};

template <typename Controller, typename Value, typename Carry>
struct promise_value_layer : public promise_state_base<Controller, Value, Carry>
{
	using typename promise_state_base<Controller, Value, Carry>::value_storage;
	using value_type = typename value_storage::value_type;
	using value_reference = typename value_storage::reference;
	using value_expr_type = value_type;
	using value_expr_move = value_type&&;
	using value_expr_copy = std::add_const_t<value_type>&;
	
	template <bool Resume, typename... Args>
	inline static constexpr bool is_nothrow_set_value =
		noexcept(std::declval<Controller&>().template acquire_set_value<Resume>(std::declval<promise_value_layer&>()))
		&& std::is_nothrow_constructible_v<value_storage, Args...>;
	
	template <bool Resume = true, typename... Args>
	constexpr auto emplace_value(Args&&... args) noexcept(is_nothrow_set_value<Resume, Args...>)
		requires (std::constructible_from<Value, Args...>)
	{
		auto handle = this->template acquire_set_value<Resume>();
		this->result_type::template emplace<0>(std::forward<Args>(args)...);
		return handle;
	}
	
	constexpr bool has_value() const noexcept
	{
		return this->index() == 0;
	}
	
	constexpr auto get_value() & -> decltype(auto)
		requires requires (value_storage& s) { *s; }
	{
		return *shion::get<0>(*this);
	}
	
	constexpr auto get_value() const& -> decltype(auto)
		requires requires (value_storage const& s) { *s; }
	{
		return *shion::get<0>(*this);
	}
	
	constexpr auto get_value() && -> decltype(auto)
		requires requires (value_storage&& s) { *s; }
	{
		return *shion::get<0>(std::move(*this));
	}
	
	constexpr auto get_value() const&& -> decltype(auto)
		requires requires (value_storage const&& s) { *s; }
	{
		return *shion::get<0>(std::move(*this));
	}
};

template <typename Controller, typename Carry>
struct promise_value_layer<Controller, void, Carry> : public promise_state_base<Controller, void, Carry>
{
	using value_type = void;
	using value_reference = void;
	using value_expr_type = void;
	
	template <bool Resume>
	inline static constexpr bool is_nothrow_set_value = noexcept(std::declval<Controller&>().template acquire_set_value<Resume>(std::declval<promise_value_layer&>()));

	template <bool Resume = true>
	constexpr auto emplace_value() noexcept(is_nothrow_set_value<Resume>)
	{
		auto handle = this->template acquire_set_value<Resume>();
		this->result_type::template emplace<0>();
		return std::move(handle);
	}
};

template <typename Controller, typename Value, typename Carry>
struct promise_carry_layer : public promise_value_layer<Controller, Value, Carry>
{
	using typename promise_value_layer<Controller, Value, Carry>::carry_storage;
	using carry_type = typename carry_storage::value_type;
	using carry_reference = typename carry_storage::reference;
	using carry_expr_type = carry_type;
	using carry_expr_move = carry_expr_type&&;
	using carry_expr_copy = std::add_const_t<carry_type>&;
	
	template <bool Resume, typename... Args>
	inline static constexpr bool is_nothrow_set_carry =
		noexcept(std::declval<Controller&>().template acquire_set_carry<Resume>(std::declval<promise_carry_layer&>()))
		&& std::is_nothrow_constructible_v<carry_storage, Args...>;
	
	template <bool Resume = true, typename... Args>
	constexpr auto emplace_carry(Args&&... args) noexcept(is_nothrow_set_carry<Resume, Args...>)
		requires (std::constructible_from<carry_storage, Args...>)
	{
		auto handle = this->template acquire_set_carry<Resume>();
		this->template emplace<1>(std::forward<Args>(args)...);
		return handle;
	}

	constexpr bool has_carry() const noexcept
	{
		return this->index() == 1;
	}
	
	constexpr auto get_carry() & -> decltype(auto)
		requires requires (carry_storage& s) { *s; }
	{
		return *shion::get<1>(*this);
	}
	
	constexpr auto get_carry() const& -> decltype(auto)
		requires requires (carry_storage const& s) { *s; }
	{
		return *shion::get<1>(*this);
	}
	
	constexpr auto get_carry() && -> decltype(auto)
		requires requires (carry_storage&& s) { *s; }
	{
		return *shion::get<1>(std::move(*this));
	}
	
	constexpr auto get_carry() const&& -> decltype(auto)
		requires requires (carry_storage const&& s) { *s; }
	{
		return *shion::get<1>(std::move(*this));
	}
};

template <typename Controller, typename Value>
struct promise_carry_layer<Controller, Value, void> : public promise_value_layer<Controller, Value, void>
{
	using carry_type = void;
	using carry_reference = void;
	using carry_expr_type = make_complete<void>;
};

struct inert_controller
{
	constexpr static auto acquire_set_value(auto&&...) -> inert_controller { return {}; }
	constexpr static auto acquire_set_carry(auto&&...) -> inert_controller { return {}; }
	constexpr static void finalize() noexcept {}
	constexpr static bool await_ready() noexcept { return true; }
	constexpr static void await_suspend(std::coroutine_handle<>) noexcept {}
	constexpr static void await_resume() noexcept {}
};


template <typename T>
class promise_state_holder
{
public:
	constexpr promise_state_holder() = default;
	constexpr promise_state_holder(const promise_state_holder&) = default;
	constexpr promise_state_holder(promise_state_holder&& other) noexcept : _handle(other.release())
	{
	}
	template <std::convertible_to<T> In>
	constexpr promise_state_holder(In&& handle) noexcept(std::is_nothrow_constructible_v<T, In>) :
		_handle(std::forward<In>(handle))
	{}

	constexpr ~promise_state_holder() = default;
	
	constexpr auto operator=(const promise_state_holder&) -> promise_state_holder& = default;
	constexpr auto operator=(promise_state_holder&& other) noexcept -> promise_state_holder&
	{
		_handle = other.release();
		return *this;
	}
	
protected:
	constexpr auto release() noexcept requires (releasable<T>)
	{
		using shion::release;
		return release(_handle);
	}
	
	constexpr auto _get_handle() & noexcept -> T&
	{
		return _handle;
	}
	
	constexpr auto _get_handle() const& noexcept -> T const&
	{
		return _handle;
	}
	
	constexpr auto _get_handle() && noexcept -> T&&
	{
		return std::move(_handle);
	}
	
	constexpr auto _get_handle() const&& noexcept -> T const&&
	{
		return std::move(_handle);
	}
	
	T _handle{};
};

template <typename T>
class promise_state_holder<std::in_place_type_t<T>>
{
public:
	constexpr promise_state_holder() = default;
	constexpr promise_state_holder(const promise_state_holder&) = default;
	constexpr promise_state_holder(promise_state_holder&& other) noexcept : _handle(other.release()) {}
	template <std::convertible_to<T> In>
	constexpr promise_state_holder(In&& handle) noexcept(std::is_nothrow_constructible_v<T, In>) :
		_handle(std::forward<In>(handle))
	{}
	constexpr ~promise_state_holder() = default;
	
	constexpr auto operator=(const promise_state_holder&) -> promise_state_holder& = default;
	constexpr auto operator=(promise_state_holder&& other) noexcept -> promise_state_holder&
	{
		_handle = other.release();
		return *this;
	}
	
	constexpr auto release() noexcept requires (releasable<T>)
	{
		using shion::release;
		return release(_handle);
	}
	
protected:
	constexpr auto _get_handle() & noexcept -> T&
	{
		return _handle;
	}
	
	constexpr auto _get_handle() const& noexcept -> T const&
	{
		return _handle;
	}
	
	constexpr auto _get_handle() && noexcept -> T&&
	{
		return std::move(_handle);
	}
	
	constexpr auto _get_handle() const&& noexcept -> T const&&
	{
		return std::move(_handle);
	}
	
	T _handle{};
};

template <typename T>
requires (std::is_reference_v<T>)
class promise_state_holder<T>
{
public:
	constexpr promise_state_holder() = default;
	template <std::convertible_to<T> In>
	constexpr promise_state_holder(In&& handle) noexcept :
		_handle(std::addressof(handle))
	{}
	
protected:
	using pointer_handle = std::add_pointer_t<std::remove_reference_t<T>>;

	constexpr auto _get_handle() const noexcept -> T
	{
		return static_cast<T>(*_handle);
	}
	
	pointer_handle _handle{};
};

template <typename T>
requires (std::is_reference_v<T>)
class promise_state_holder<std::in_place_type_t<T>>
{
public:
	constexpr promise_state_holder() = default;
	template <std::convertible_to<T> In>
	constexpr promise_state_holder(In&& handle) noexcept(std::is_nothrow_constructible_v<T, In>) :
		_handle(std::forward<In>(handle))
	{}
	
protected:
	constexpr auto _get_handle() const noexcept -> T
	{
		return static_cast<T>(_handle);
	}
	
	T _handle{};
};

template <typename T>
class promise_state_holder<T*>
{
public:
	constexpr promise_state_holder() = default;
	constexpr promise_state_holder(const promise_state_holder& other) = default;

	constexpr promise_state_holder(promise_state_holder&& other) noexcept : _handle(other.release()) {}

	constexpr promise_state_holder(T* ptr) noexcept : _handle(ptr) {}
	constexpr ~promise_state_holder() = default;
	
	constexpr auto operator=(const promise_state_holder&) -> promise_state_holder& = default;
	constexpr auto operator=(promise_state_holder&& other) noexcept -> promise_state_holder&
	{
		_handle = other.release();
		return *this;
	}

	constexpr T* release() noexcept
	{
		using shion::release;
		return release(_handle);
	}

protected:
	constexpr T* _get_handle() const noexcept
	{
		return _handle;
	}
	
	
	T* _handle{};
};

template <typename T>
class promise_state_accessor_base;

template <typename T>
	requires requires (T const &t) { *t; }
class promise_state_accessor_base<T> : public promise_state_holder<T>
{
public:
	using promise_state_holder<T>::promise_state_holder;
	using promise_state_type = T;
	using propagate_type = std::conditional_t<std::is_copy_constructible_v<T>, T, T&>;

	constexpr static bool is_valid_state(T const& state) noexcept
	{
		if constexpr (requires { static_cast<bool>(state); })
		{
			return static_cast<bool>(state);
		}
		else
		{
			return true;
		}
	}
	
	constexpr static auto get_promise_state(T& state) noexcept -> decltype(auto)
	{
		SHION_ASSERT(is_valid_state(state));
		return *state;
	}
	
	constexpr static auto get_promise_state(T const& state) noexcept -> decltype(auto)
	{
		SHION_ASSERT(is_valid_state(state));
		return *state;
	}
	
	constexpr static auto get_promise_state(T&& state) noexcept -> decltype(auto)
	{
		SHION_ASSERT(is_valid_state(state));
		return *std::move(state);
	}
	
	constexpr static auto get_promise_state(T const&& state) noexcept -> decltype(auto)
	{
		SHION_ASSERT(is_valid_state(state));
		return *std::move(state);
	}
};

template <typename T>
requires (std::is_reference_v<T>)
class promise_state_accessor_base<T> : public promise_state_holder<T>
{
public:
	using promise_state_holder<T>::promise_state_holder;
	using promise_state_type = T;
	
	explicit(!std::convertible_to<std::remove_reference_t<T>, T>) constexpr promise_state_accessor_base(promise_state_accessor_base<std::remove_reference_t<T>> other) :
		promise_state_holder<T>(static_cast<T>(other.state))
	{
	}
	
	constexpr static auto get_promise_state(T&& handle) noexcept -> decltype(auto)
	{
		return handle;
	}

	constexpr static bool is_valid_state(std::add_const_t<T>&) noexcept
	{
		return true;
	}
};

template <typename T>
class promise_state_accessor_base<std::in_place_type_t<T>> : public promise_state_holder<std::in_place_type_t<T>>
{
public:
	using promise_state_holder<std::in_place_type_t<T>>::promise_state_holder;
	using promise_state_type = T;
	using propagate_type = std::in_place_type_t<T&>;
	
	static constexpr bool is_valid_state(T const&) noexcept { return true; }
	
	constexpr static auto get_promise_state(T& state) noexcept -> decltype(auto)
	{
		return state;
	}
	
	constexpr static auto get_promise_state(T&& state) noexcept -> decltype(auto)
	{
		return std::move(state);
	}
	
	constexpr static auto get_promise_state(T const& state) noexcept -> decltype(auto)
	{
		return state;
	}
	
	constexpr static auto get_promise_state(T const&& state) noexcept -> decltype(auto)
	{
		return std::move(state);
	}
};

template <typename T>
class promise_state_accessor_base<std::coroutine_handle<T>> : public promise_state_holder<std::coroutine_handle<T>>
{
public:
	using promise_state_holder<std::coroutine_handle<T>>::promise_state_holder;
	using promise_state_type = T;

	static constexpr bool is_valid_state(std::coroutine_handle<T> handle) noexcept
	{
		return static_cast<bool>(handle);
	}
	
	constexpr static auto get_promise_state(std::coroutine_handle<T> handle) noexcept -> decltype(auto)
	{
		return handle.promise().get_promise_state();
	}

	constexpr auto get_coroutine_handle() const noexcept
	{
		return this->_get_handle();
	}
};

template <typename T>
class promise_state_accessor_base : public promise_state_holder<T>
{
public:
	using promise_state_holder<T>::promise_state_holder;
	using promise_state_type = T;
	using propagate_type = std::in_place_type_t<T&>;
	
	static constexpr bool is_valid_state(T const&) noexcept { return true; }
	
	constexpr static auto get_promise_state(T& state) noexcept -> decltype(auto)
	{
		return state;
	}
	
	constexpr static auto get_promise_state(T const& state) noexcept -> decltype(auto)
	{
		return state;
	}
	
	constexpr static auto get_promise_state(T&& state) noexcept -> decltype(auto)
	{
		return std::move<T>(state);
	}
	
	constexpr static auto get_promise_state(T const&& state) noexcept -> decltype(auto)
	{
		return std::move<T>(state);
	}
};

template <typename T>
class promise_state_accessor_base<std::shared_ptr<T>> : public promise_state_holder<std::shared_ptr<T>>
{
public:
	using promise_state_holder<std::shared_ptr<T>>::promise_state_holder;
	using promise_state_type = T;
	using propagate_type = std::shared_ptr<T>;
	
	static constexpr bool is_valid_state(std::shared_ptr<T> const& ptr) noexcept { return ptr != nullptr; }
	
	constexpr static auto get_promise_state(const std::shared_ptr<T>& ptr) noexcept -> decltype(auto)
	{
		return *ptr;
	}
};

}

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

template <typename T>
class promise_state_accessor : public detail::coro::promise_state_accessor_base<T>
{
private:
	using base = detail::coro::promise_state_accessor_base<T>;

public:
	using typename base::promise_state_type;
	using base::base;
	using base::operator=;
	using base::get_promise_state;
	using base::is_valid_state;
	
	constexpr bool is_valid_state() const noexcept
	{
		return base::is_valid_state(this->_get_handle());
	}
	
	constexpr auto get_promise_state() & noexcept -> decltype(auto)
	{
		return base::get_promise_state(this->_get_handle());
	}
	
	constexpr auto get_promise_state() const& noexcept -> decltype(auto)
	{
		return base::get_promise_state(this->_get_handle());
	}
	
	constexpr auto get_promise_state() && noexcept -> decltype(auto)
	{
		return base::get_promise_state(std::move(*this)._get_handle());
	}
	
	constexpr auto get_promise_state() const&& noexcept -> decltype(auto)
	{
		return base::get_promise_state(std::move(*this)._get_handle());
	}
	
	template <typename U>
	constexpr auto await(std::coroutine_handle<U> handle) -> decltype(auto)
	{
		SHION_ASSERT(this->is_valid_state());
		return this->get_promise_state().await(std::move(handle));
	}

	constexpr bool ready() const noexcept
	{
		SHION_ASSERT(this->is_valid_state());
		return this->get_promise_state().ready();
	}
};

template <typename T>
class promise_state_owner : public promise_state_accessor<T>
{
protected:
	using base = promise_state_accessor<T>;

	constexpr bool _abandon(auto&& handle)
	{
		bool abandoned = true;
		on_scope_exit cleanup = [&] {
			if (abandoned)
			{
				if constexpr (destroyable<std::remove_cvref_t<decltype(handle)>>)
				{
					using shion::destroy;
					debug_print("promise_state_owner {:p} destroying {:p}", (void*)this, (void*)&base::get_promise_state(handle));
					destroy(handle);
				}
			}
		};
		
		debug_print("promise_state_owner {:p} abandoning {:p}", (void*)this, (void*)&base::get_promise_state(handle));
		abandoned = base::get_promise_state(handle).abandon(false);
		return abandoned;
	}

	constexpr bool _abandon()
	{
		return _abandon(this->_get_handle());
	}

public:
	using base::base;

	explicit constexpr promise_state_owner(const promise_state_owner& other) requires (std::copy_constructible<base>) :
		base(other)
	{
		if (this->is_valid_state())
			this->get_promise_state().grab();
	}

	constexpr promise_state_owner(promise_state_owner&&) = default;
	constexpr ~promise_state_owner()
	{
		if (!this->is_valid_state())
			return;
		
		_abandon(this->_get_handle());
	}

	constexpr auto operator=(const promise_state_owner&) -> promise_state_owner& = delete; // force move-assign from explicit
	constexpr auto operator=(promise_state_owner&& other) noexcept -> promise_state_owner&
		requires (std::movable<promise_state_accessor<T>>)
	{
		if (this->is_valid_state())
			_abandon(this->_get_handle());
		promise_state_accessor<T>::operator=(std::move(other));
		return *this;
	}

	constexpr bool abandon() noexcept
	{
		if (!this->is_valid_state())
			return false;

		if constexpr (requires (promise_state_owner* self) { self->release(); })
		{
			return _abandon(this->release());
		}
		else
		{
			return _abandon();
		}
	}
};

}

namespace detail::coro
{

template <typename T>
struct accessor_propagate_helper
{
	using type = T;
};

template <typename T>
requires requires { typename T::propagate_type; }
struct accessor_propagate_helper<T>
{
	using type = T::propagate_type;
};

template <typename T>
using propagate_accessor = accessor_propagate_helper<T>::type;

}

}

#endif // SHION_PROMISE_STATE_HPP_
