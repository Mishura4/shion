#ifndef SHION_ASYNC_PROMISE_HPP_
#define SHION_ASYNC_PROMISE_HPP_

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
#include <shion/coro/coro.hpp>
#include <shion/coro/detail/_simple_promise.hpp>
#include <shion/coro/concurrent_flush.hpp>
#endif

namespace SHION_NAMESPACE
{

namespace detail::coro
{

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
	using simple_continuation_controller::release_awaiter;
	using simple_continuation_controller::grab;

	auto await(detail::coro::std_coroutine::coroutine_handle<> handle)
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

	bool abandon([[maybe_unused]] bool is_final_suspend) noexcept
	{
		auto previous = state.fetch_or(is_final_suspend ? flags::sf_done : flags::sf_broken, std::memory_order_relaxed);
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

}

namespace coro
{

SHION_EXPORT template <typename Reference, typename Value = void>
class async_coro_promise : public basic_coro_promise<detail::coro::atomic_continuation_controller, Reference, Value>
{
	using base = basic_coro_promise<detail::coro::atomic_continuation_controller, Reference, Value>;

public:
	using awaitable = async<Reference, Value>;
	
	using base::base;
	using base::operator=;

	constexpr static auto initial_suspend() -> std::suspend_never { return {}; }
};

}

namespace detail::coro
{

template <typename T, typename Promise = async_coro_promise<T, void>>
class async_callback : promise_state_owner<std::coroutine_handle<Promise>>
{
private:
	using handle_type = std::coroutine_handle<Promise>;
	using base = promise_state_owner<handle_type>;

public:
	using signature = void(T);
	using base::base;

	template <std::convertible_to<T> U>
	void operator()(U&& value) const
	{
		this->get_promise_state().emplace_value(std::forward<U>(value));
	}
};

template <typename Promise>
class async_callback<void, Promise> : promise_state_owner<std::coroutine_handle<Promise>>
{
private:
	using handle_type = std::coroutine_handle<Promise>;
	using base = promise_state_owner<handle_type>;

public:
	using signature = void();
	using base::base;

	void operator()() const
	{
		this->get_promise_state().emplace_value();
	}
};

}

}

#endif // SHION_SHARED_PROMISE_HPP_
