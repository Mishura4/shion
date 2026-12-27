#pragma once

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#include <shion/common.hpp>
#include <shion/coro/coro_common.hpp>
#include <shion/coro/awaitable.hpp>

#include <utility>
#include <type_traits>
#include <optional>
#include <functional>
#include <mutex>
#include <exception>
#include <atomic>

#include <iostream> // std::cerr in final_suspend
#endif

namespace SHION_NAMESPACE
{

namespace detail::coro
{

struct task_dummy
{
	int* handle_dummy = nullptr;
};

}

namespace detail::coro
{

template <typename Reference, typename Value, typename Allocator>
class task_promise : public basic_coro_promise<detail::coro::shared_continuation_controller<Allocator>, Reference, Value>
{
	using base = basic_coro_promise<detail::coro::shared_continuation_controller<Allocator>, Reference, Value>;

public:
	using base::base;
	using base::operator=;
	using awaitable = task<Reference, Value, Allocator>;

	constexpr static auto initial_suspend() -> std::suspend_never { return {}; }
};

template <typename Reference, typename Value, typename Allocator>
class shared_task_promise : public basic_coro_promise<detail::coro::shared_continuation_controller<Allocator>, Reference, Value>
{
	using base = basic_coro_promise<detail::coro::shared_continuation_controller<Allocator>, Reference, Value>;

public:
	using base::base;
	using base::operator=;
	using awaitable = task<Reference, Value, Allocator>;

	constexpr static auto initial_suspend() -> std::suspend_never { return {}; }
};

}

namespace tags
{

struct from_awaitable {};

}

namespace coro
{

using tags::from_awaitable;

/**
 * @class task task.h coro/task.h
 * @brief A coroutine task. It starts immediately on construction and can be co_await-ed by multiple clients, making it perfect for parallel coroutines returning a value.
 */
template <typename Reference, typename Value, typename Allocator>
class task : public basic_coroutine<Reference, detail::coro::task_promise<Reference, Value, Allocator>>
{
	using base = basic_coroutine<Reference, detail::coro::task_promise<Reference, Value, Allocator>>;

	friend class shared_task<Reference, Value, Allocator>;

public:
	using base::base;
};

/**
 * @class task task.h coro/task.h
 * @brief A coroutine task. It starts immediately on construction and can be copyed around and co_await-ed by multiple clients, making it perfect for parallel coroutines returning a value.
 */
template <typename Reference, typename Value, typename Allocator>
class shared_task : public basic_awaitable<
	Reference, promise_state_owner<std::coroutine_handle<detail::coro::task_promise<Reference, Value, Allocator>>>
>
{
	using base = basic_awaitable<
		Reference, promise_state_owner<std::coroutine_handle<detail::coro::task_promise<Reference, Value, Allocator>>>
	>;

	template <typename T>
	static auto _from_awaitable(T awaitable) -> shared_task
	{
		co_return co_await awaitable;
	}

public:
	using promise_type = typename task<Reference, Value, Allocator>::promise_type;

	shared_task() = default;
	shared_task(const shared_task& other) :
		base(other.get_coroutine_handle())
	{
	}

	shared_task(task<Reference, Value, Allocator> other) :
		base(std::move(other))
	{}

	explicit shared_task(async<Reference, Value> other) :
		base(_from_awaitable(std::move(other)))
	{}

	explicit shared_task(co_awaitable<Reference, Value> other) :
		base(_from_awaitable(std::move(other)))
	{}

	template <typename T>
	explicit shared_task(from_awaitable, T&& awaitable) :
		base(_from_awaitable(std::forward<T>(awaitable)))
	{}

	shared_task(shared_task&&) = default;
	~shared_task() = default;

	shared_task& operator=(shared_task&&) = default;
	shared_task& operator=(const shared_task& other)
	{
		this->get_coroutine_handle() = other.get_coroutine_handle();
		return *this;
	}
};

SHION_EXPORT template <typename Reference, typename Value, typename Allocator>
shared_task(task<Reference, Value, Allocator>) -> shared_task<Reference, Value, Allocator>;

SHION_EXPORT template <typename Reference, typename Value>
shared_task(async<Reference, Value>) -> shared_task<Reference, Value>;


SHION_EXPORT template <typename T>
shared_task(from_awaitable, T) -> shared_task<typename T::value_type>;

SHION_EXPORT template <typename T>
auto share(T&& value)
{
	return shared_task(from_awaitable{}, std::forward<T>(value));
}

}

namespace detail::coro
{

static_assert(is_placeholder_for<task<void>, task_dummy>);
static_assert(is_placeholder_for<task<int>, task_dummy>);

}

} // namespace shion
