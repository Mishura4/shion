//
// Created by miuna on 3/31/2026.
//

#ifndef SHION_SIMPLE_PROMISE_HPP_
#define SHION_SIMPLE_PROMISE_HPP_

#include <shion/common/defines.hpp>

#include "shion/coro/job.hpp"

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
#include <shion/coro/coro.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

SHION_EXPORT template <typename Controller, typename Ref, typename Value, typename YieldRef = void, typename YieldValue = void>
class basic_coro_promise;

SHION_EXPORT template <typename Controller, typename Value, typename Carry, template <typename> typename StateHolder = std::in_place_type_t>
struct basic_promise;

SHION_EXPORT template <typename Controller>
class suspend_and_continue
{
public:
	constexpr suspend_and_continue() = default;

	constexpr suspend_and_continue(Controller* handler) noexcept :
		_self(handler)
	{
	}
	
	constexpr ~suspend_and_continue()
	{
		if (!_self)
			return;
		
		if (auto awaiter = _self->release_awaiter())
		{
			awaiter.resume(); // terminates if it throws, intended
		}
	}

	constexpr static bool await_ready() noexcept { return false; }
	constexpr auto        await_suspend(detail::coro_handle<> self_coroutine) noexcept -> detail::coro_handle<>
	{
		if (auto controller = std::exchange(_self, nullptr))
		{
			auto awaiter = controller->release_awaiter();
			if (awaiter != nullptr)
			{
				return awaiter;
			}
			self_coroutine.destroy();
		}
		return std::noop_coroutine();
	}
	constexpr static void await_resume() noexcept {}
	constexpr static void finalize() noexcept {}

private:
	Controller* _self   = nullptr;
};

SHION_EXPORT template <typename Ref, typename Value = void>
class co_awaitable;

}

namespace detail::coro
{

using namespace SHION_NAMESPACE::coro;

/**
 * @brief State of a promise
 */
enum state_flags {
	/**
	 * @brief Promise is empty
	 */
	sf_none = 0b0000000,

	/**
	 * @brief Promise has spawned an awaitable
	 */
	sf_has_awaitable = 0b00000001,

	/**
	 * @brief Promise is being awaited
	 */
	sf_awaited = 0b00000010,

	/**
	 * @brief Promise has a result
	 */
	sf_ready = 0b00000100,

	/**
	 * @brief Promise has completed, no more results are expected
	 */
	sf_done = 0b00001000,

	/**
	 * @brief Promise was broken - future or promise is gone
	 */
	sf_broken = 0b0010000
};

template <typename Controller, typename Value, typename Carry>
struct promise_state_base : public Controller, public basic_result<shion::storage<Value>, shion::storage<Carry>>
{
	using result_type = basic_result<shion::storage<Value>, shion::storage<Carry>>;
	using value_storage = shion::storage<Value>;
	using carry_storage = shion::storage<Carry>;
	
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
		this->template emplace<0>();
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

	constexpr auto release_awaiter(coro_handle<> exchange = std::noop_coroutine()) noexcept -> detail::std_coroutine::coroutine_handle<>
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

	static constexpr bool abandon() noexcept
	{
		return true;
	}

	static constexpr bool ready() noexcept
	{
		return true;
	}
};

class atomic_continuation_controller : protected simple_continuation_controller
{
protected:
	using flags = detail::coro::state_flags;

	/**
	 * @brief State of the awaitable tied to this promise.
	 */
	std::atomic<uint8> state = flags::sf_none;

public:
	using simple_continuation_controller::has_awaiter;

	auto await(detail::std_coroutine::coroutine_handle<> handle)
	{
		auto previous_flags = state.fetch_or(flags::sf_awaited);
		if (previous_flags & flags::sf_awaited) {
			throw logic_exception("awaitable is already being awaited");
		}
		// TODO: RACE CONDITION ON AWAITER?
		if (previous_flags & flags::sf_ready) [[unlikely]] {
			return handle;
		}
		return simple_continuation_controller::await(handle);
	}

	/**
	 * @brief Notify a currently awaiting coroutine that the result is ready.
	 */
	void notify_awaiter()
	{
		if (state.load(std::memory_order_acquire) & flags::sf_awaited)
		{
			SHION_ASSUME(this->has_awaiter());
			simple_continuation_controller::notify_awaiter();
		}
	}

	void mark_ready(bool notify)
	{
		[[maybe_unused]] auto previous_value = this->state.fetch_or(flags::sf_ready, std::memory_order_seq_cst);
		if (notify && (previous_value & flags::sf_awaited))
		{
			this->notify_awaiter();
		}
	}

	void mark_awaited()
	{
		[[maybe_unused]] auto previous_value = this->state.fetch_or(flags::sf_ready, std::memory_order_seq_cst);
		auto previous_flags = state.fetch_or(flags::sf_has_awaitable, std::memory_order_acq_rel);
		if (previous_flags & flags::sf_has_awaitable) [[unlikely]] {
			throw logic_exception{"an awaitable was already created from this promise"};
		}
	}

	bool ready() const noexcept
	{
		auto value = state.load(std::memory_order_relaxed);
		return value & flags::sf_ready;
	}

	bool abandon() noexcept
	{
		auto previous = state.fetch_or(flags::sf_broken, std::memory_order_relaxed);
		return (previous & (sf_done | sf_broken)) != 0;
	}

	bool done(std::memory_order order = std::memory_order_relaxed) const noexcept
	{
		return state.load(order) & flags::sf_done;
	}

	template <bool Resume>
	class set_value : public move_only_skeleton
	{
	public:
		constexpr set_value(atomic_continuation_controller* handler) noexcept :
			_self(handler)
		{
		}
		
		constexpr set_value(set_value&&) = default;
		constexpr set_value(set_value const&) = delete;
		
		constexpr auto operator=(set_value&&) -> set_value& = default;
		constexpr auto operator=(set_value const&) -> set_value& = delete;

		constexpr ~set_value()
		{
			finalize(); // terminates if resume throws, intended
		}

		constexpr void finalize() noexcept(!Resume)
		{
			if (!_self)
				return;

			auto controller = std::exchange(_self, nullptr);
			auto prev = controller->state.fetch_or(flags::sf_ready, std::memory_order_acq_rel);
			SHION_ASSERT(!(prev & flags::sf_ready));
			
			if constexpr (Resume)
			{
				if ((prev & flags::sf_awaited) == flags::sf_awaited) // we have an awaiter
				{
					if (auto handle = controller->release_awaiter())
					{
						handle.resume();
					}
					else
					{
						SHION_ASSERT(handle, "we have awaited in flags but no awaiter, something went very wrong");
					}
				}
			}
		}

	private:
		observer_ptr<atomic_continuation_controller> _self;
	};

	template <bool Resume = true>
	constexpr auto acquire_set_carry(auto&&...) noexcept -> set_value<Resume>
	{
		return { this };
	}

	template <bool Resume = true>
	constexpr auto acquire_set_value(auto&&...) -> set_value<Resume>
	{
		return { this };
	}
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
	
	T _handle;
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
	
	T _handle;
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
	
	pointer_handle _handle;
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
	
	T _handle;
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
	
	
	T* _handle;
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
	using propagate_type = promise_state_accessor_base<std::conditional_t<std::is_copy_constructible_v<T>, T, T&>>;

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
	using propagate_type = promise_state_accessor_base&;
	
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
	using propagate_type = promise_state_accessor_base<std::in_place_type_t<T&>>;
	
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
	using propagate_type = promise_state_accessor_base<std::in_place_type_t<T&>>;
	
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

} // namespace detail::coro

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

SHION_EXPORT template <typename T>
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

SHION_EXPORT template <typename T>
class promise_state_owner : public promise_state_accessor<T>
{
private:
	constexpr void _abandon(auto&& state)
	{
		bool abandoned = true;
		on_scope_exit cleanup = [&] {
			if (abandoned)
			{
				if constexpr (destroyable<std::remove_cvref_t<decltype(state)>>)
				{
					using shion::destroy;
					destroy(state);
				}
			}
		};

		if constexpr (requires { state.abandon(this); })
			abandoned = promise_state_accessor<T>::get_promise_state(state).abandon(this);
		else
			abandoned = promise_state_accessor<T>::get_promise_state(state).abandon();
	}

public:
	using promise_state_accessor<T>::promise_state_accessor;
	
	constexpr promise_state_owner() = default;
	explicit constexpr promise_state_owner(const promise_state_owner&) = default;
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

	constexpr void abandon() noexcept requires(requires (promise_state_owner* self) { self->release(); })
	{
		if (!this->is_valid_state())
			return;
		
		_abandon(this->release());
	}
};

template <typename Controller, typename Value, typename Carry, template <typename> typename StateHolder>
struct basic_promise : protected StateHolder<promise_state<Controller, Value, Carry>>
{
protected:
	using accessor = StateHolder<promise_state<Controller, Value, Carry>>;
	using propagate_accessor = typename accessor::propagate_type;
	using default_awaitable = basic_awaitable<Value, propagate_accessor>;
	using value_storage = typename accessor::promise_state_type::value_storage;
	using carry_storage = typename accessor::promise_state_type::carry_storage;
	
	friend accessor;

public:
	using typename accessor::promise_state_type;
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
	requires requires (Controller controller, basic_promise self)
	{
		{ controller.template spawn_awaitable<typename std::remove_cvref_t<Self>::awaitable>(static_cast<Cast>(self)) } -> std::destructible;
	}
	constexpr auto get_awaitable(this Self&& self) -> decltype(auto)
	{
		using awaitable_type = typename std::remove_cvref_t<Self>::awaitable;
		auto& state = std::forward<Self>(self).get_promise_state();
		return state.template spawn_awaitable<awaitable_type>(static_cast<Cast>(self));
	}
};

template <typename State>
using coro_promise_state_owner = promise_state_owner<std::in_place_type_t<State>>;

template <typename Controller, typename Ref, typename Value, typename YieldRef, typename YieldValue>
class basic_coro_promise_base : public basic_promise<
	Controller,
	std::conditional_t<std::is_void_v<Value>, Ref, Value>,
	std::conditional_t<std::is_void_v<YieldValue>, YieldRef, YieldValue>,
	coro_promise_state_owner
>
{
private:
	using base = basic_promise<
		Controller,
		std::conditional_t<std::is_void_v<Value>, Ref, Value>,
		std::conditional_t<std::is_void_v<YieldValue>, YieldRef, YieldValue>,
		coro_promise_state_owner
	>;
	
public:
	using base::base;
	using base::get_promise_state;
	using typename base::value_type;
	using typename base::promise_state_type; // Expose this as public ; because coroutine stuff often needs it

	constexpr void unhandled_exception() noexcept
	{
		this->emplace_exception(std::current_exception());
	}

	static constexpr auto initial_suspend() noexcept -> std::suspend_always { return {}; }

	constexpr auto final_suspend() noexcept -> suspend_and_continue<Controller>
	{
		return suspend_and_continue<Controller>{ std::addressof(this->get_promise_state()) };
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
	using awaitable = co_awaitable<Ref, Value>;

protected:
	using base::get_awaitable;
};

}

}

#endif // SHION_SIMPLE_PROMISE_HPP_
