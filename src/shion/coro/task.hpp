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


#ifdef __clang__
#	if __clang_major__ < 23 // https://github.com/llvm/llvm-project/issues/193412
#		define SHION_SHARED_TASK_NO_BYPASS_TASK 1
#	endif
#endif

#ifndef SHION_SHARED_TASK_NO_BYPASS_TASK
#	define SHION_SHARED_TASK_NO_BYPASS_TASK 1
#endif

#if SHION_SHARED_TASK_NO_BYPASS_TASK

template <typename Reference, typename Value, typename Allocator>
class shared_task_promise : public task_promise<Reference, Value, Allocator>
{
	using base = task_promise<Reference, Value, Allocator>;

public:
	using base::base;
	using base::operator=;
	using awaitable = shared_task<Reference, Value, Allocator>;

	constexpr static auto initial_suspend() -> std::suspend_never { return {}; }
};

#else

template <typename Reference, typename Value, typename Allocator>
using shared_task_promise = task_promise<Reference, Value, Allocator>;

#endif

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

	auto share() -> shared_task<Reference, Value>
	;
};

/**
 * @class task task.h coro/task.h
 * @brief A coroutine task. It starts immediately on construction and can be copyed around and co_await-ed by multiple clients, making it perfect for parallel coroutines returning a value.
 */
template <typename Reference, typename Value, typename Allocator>
class shared_task : public basic_awaitable<
	Reference, promise_state_owner<std::coroutine_handle<detail::coro::shared_task_promise<Reference, Value, Allocator>>>
>
{
	using base = basic_awaitable<
		Reference, promise_state_owner<std::coroutine_handle<detail::coro::shared_task_promise<Reference, Value, Allocator>>>
	>;

	template <typename T>
	static auto _from_awaitable(T awaitable) -> shared_task
	{
		co_return co_await awaitable;
	}

public:
	using promise_type = typename detail::coro::shared_task_promise<Reference, Value, Allocator>;
	using base::base;

	shared_task() = default;
	shared_task(const shared_task& other) :
		base(other)
	{
	}

#if SHION_SHARED_TASK_NO_BYPASS_TASK
	shared_task(task<Reference, Value, Allocator> other) :
		base(_from_awaitable(std::move(other)))
	{}
#else
	shared_task(task<Reference, Value, Allocator> other) :
		base(std::move(other))
	{}
#endif

	explicit shared_task(async<Reference, Value> other) :
		base(_from_awaitable(std::move(other)))
	{}

	explicit shared_task(awaitable<Reference, Value> other) :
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
		static_cast<base&>(*this) = other;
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

template <typename Reference, typename Value, typename Allocator>
auto task<Reference, Value, Allocator>::share() -> shared_task<Reference, Value>
{
	return shared_task<Reference, Value>(from_awaitable{}, std::move(*this));
}

}

namespace detail::coro
{

static_assert(is_placeholder_for<task<void>, task_dummy>);
static_assert(is_placeholder_for<task<int>, task_dummy>);

}

} // namespace shion
