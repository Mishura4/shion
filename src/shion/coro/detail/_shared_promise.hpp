#ifndef SHION_SHARED_PROMISE_HPP_
#define SHION_SHARED_PROMISE_HPP_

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

template <typename Allocator = void>
class shared_continuation_controller : private concurrent_flush<coro_handle<>, Allocator>
{
	using _flush_type = concurrent_flush<coro_handle<>, Allocator>;
	using _flush_node = _flush_type::node;
	using _flush_node_handle = _flush_type::node_unique_ptr;
	using _flush_iterator = _flush_type::owning_iterator;
	using _awaiter = suspend_and_continue<shared_continuation_controller>;

	auto _connect(std::atomic<_flush_node*>& head, _flush_node_handle& handle) noexcept -> _flush_node*
	{
		auto ptr  = handle.get();
		ptr->next = _mother_node; // Connect to the mother node to check if the queue has been resumed.
		while (!head.compare_exchange_weak(ptr->next, ptr, std::memory_order_release, std::memory_order_relaxed))
		{
			// If the head is null, it means that the queue has been emptied from being resumed,
			// and we should not push the coroutine.
			if (ptr->next == nullptr)
			{
				return nullptr;
			}
		}
		return handle.release();
	}
	
	struct _releaser
	{
		struct promise_type
		{
			static constexpr void return_void() noexcept
			{
			}
			
			static constexpr void unhandled_exception() noexcept
			{
				try
				{
					throw;
				}
				catch (const std::exception& e)
				{
					debug_print("Exception thrown from a coroutine awaiting on a shared controller: {}", e.what());
				}
				catch (...)
				{
					debug_print("Unknown exception thrown from a coroutine awaiting on a shared controller.");
				}
				std::terminate();
			}

			static constexpr auto initial_suspend() noexcept -> std::suspend_always
			{
				return {};
			}

			static constexpr auto final_suspend() noexcept -> std::suspend_never
			{
				return {};
			}
			
			_releaser get_return_object()
			{
				return { std::coroutine_handle<promise_type>::from_promise(*this) };
			}
		};
		
		std::coroutine_handle<promise_type> _handle = nullptr;
	};
	
	auto _get_releaser_handle(coro_handle<> exchange) -> std::coroutine_handle<typename _releaser::promise_type>
	{
		debug_print("{}", sizeof(_flush_node));
		debug_print("popping all coroutines from {:p} to release", (void*)this);
		_flush_iterator it;
		if (exchange == nullptr)
			it = this->begin();
		else
			it = this->begin_exchange(exchange);
		
		if (it == std::default_sentinel)
		{
			debug_print("releasing {:p} awaiters: none found", (void*)this);
			return nullptr;
		}
		debug_print("releasing {:p} awaiters: SOME found", (void*)this);
		
		auto releaser = [](_flush_iterator _it) -> _releaser
		{
			int counter = 0;
			while (_it != std::default_sentinel)
			{
				++counter;
				debug_print("releasing and resuming {:p}", _it->address());
				_it->resume();
				++_it;
			}
			debug_print("resumed {} coroutines", counter);
			co_return;
		}(std::move(it));
		return releaser._handle;
	}

public:
	using controller_type = shared_continuation_controller;
	
	shared_continuation_controller()
	{
		_mother_node = this->_push(&_flush_type::_connect, std::noop_coroutine());
		debug_print("construct {:p}: default", (void*)this);
	}
	
	shared_continuation_controller(shared_continuation_controller&& other) = delete;

	~shared_continuation_controller()
	{
		debug_print("delete {:p}", (void*)this);
	}

	auto operator=(shared_continuation_controller&&) -> shared_continuation_controller& = delete;

	auto release_awaiter(coro_handle<> exchange = {}) noexcept -> std_coroutine::coroutine_handle<>
	{
		return _get_releaser_handle(exchange);
	}

	auto await(coro_handle<> suspended_coroutine) noexcept -> coro_handle<>
	{
		auto connector = std::bind_front(&shared_continuation_controller::_connect, this);
		auto node = this->_push(connector, suspended_coroutine);
		if (node == nullptr)
		{
			// Queue is resumed, return the suspended coroutine to be resumed immediately.
			return suspended_coroutine;
		}
		else
		{
			// Queue is still valid, don't resume on this thread.
			return std::noop_coroutine();
		}
	}

	void notify_awaiter()
	{
		debug_print("notifying {:p} awaiters", (void*)this);
		this->flush([](coro_handle<> handle)
		{
			handle.resume();
		});
	}
	
	void mark_ready(bool notify)
	{
		if (notify)
			notify_awaiter();
	}
	
	static void mark_awaited()
	{
		// Nothing to do here. This is only for the atomic controller
	}

	void grab() noexcept
	{
		auto refcount = _num_tasks.fetch_add(1, std::memory_order_relaxed);
		debug_print("grabbing {:p}: refcount was {}", (void*)this, refcount);
	}
	
	bool abandon([[maybe_unused]] bool is_final_suspend) noexcept
	{
		auto refcount = _num_tasks.fetch_sub(1, std::memory_order_acq_rel);
		debug_print("Abandon {:p}: refcount was {}", (void*)this, refcount);
		if (refcount > 1)
			return false;

		debug_print("Abandon {:p}: notifying awaiters", (void*)this);
		auto flushed = this->flush([](coro_handle<> handle)
		{
			try
			{
				debug_print("Abandon: flushing {:p}", handle.address());
				handle.resume();
			}
			catch (const std::exception& e)
			{
				debug_print("Exception on abandon. This should not happen as no coroutines should be waiting: {}", e.what());
				std::terminate();
			}
			catch (...)
			{
				debug_print("Unknown exception on abandon. This should not happen as no coroutines should be waiting");
				std::terminate();
			}
		});
		debug_print("Flushed {} awaiters", flushed);
		return true;
	}

	bool done(std::memory_order order = std::memory_order_relaxed) const noexcept
	{
		return this->_flush_type::empty(order);
	}

	bool ready(std::memory_order order = std::memory_order_relaxed) const noexcept
	{
		return done(order);
	}

	template <bool Resume = true>
	constexpr auto acquire_set_carry(auto&&...) noexcept
	{
		if constexpr (Resume)
			return _awaiter{ this };
		else
			return inert_controller{};
	}

	template <bool Resume = true>
	constexpr auto acquire_set_value(auto&&...) noexcept
	{
		if constexpr (Resume)
			return _awaiter{ this };
		else
			return inert_controller{};
	}

private:
	/**
	 * @brief Node containing a dummy coroutine, emptied when the queue is resumed i.e. when the coroutine finishes.
	 * 
	 * @details This allows us to check if the queue has been resumed by checking
	 * if the mother node is still in the queue.
	 */
	_flush_node* _mother_node = nullptr;

	/**
	 * @brief Ref counter for the number of tasks having access to this coroutine.
	 */
	std::atomic<ssize_t> _num_tasks = 2;
};

}

}

#endif
