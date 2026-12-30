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
class task : public detail::coro::basic_async<Reference, detail::coro::task_promise<Reference, Value, Allocator>>
{
	using base = detail::coro::basic_async<Reference, detail::coro::task_promise<Reference, Value, Allocator>>;

	template <typename T>
	static auto _from_awaitable(T awaitable) -> task
	{
		co_return co_await awaitable;
	}

public:
	using base::base;

	explicit task(async<Reference, Value> other) :
		base(_from_awaitable(std::move(other)))
	{}

	template <typename T>
	explicit task(from_awaitable, T&& awaitable) :
		base(_from_awaitable(std::forward<T>(awaitable)))
	{}
	
	task(task const&) = default;
	task(task&&) = default;
	~task() = default;

	task& operator=(task&&) = default;
	task& operator=(const task& other)
	{
		static_cast<base&>(*this) = other;
		return *this;
	}

	auto share() -> task { return *this; }
};

SHION_EXPORT template <typename Reference, typename Value, typename Allocator>
task(task<Reference, Value, Allocator>) -> task<Reference, Value, Allocator>;

SHION_EXPORT template <typename Reference, typename Value>
task(async<Reference, Value>) -> task<Reference, Value>;


SHION_EXPORT template <typename T>
task(from_awaitable, T) -> task<typename T::value_type>;

SHION_EXPORT template <typename T>
auto share(T&& value)
{
	return task(from_awaitable{}, std::forward<T>(value));
}

static_assert(std::movable<task<int>>);
static_assert(std::copyable<task<int>>);

}

namespace detail::coro
{

static_assert(is_placeholder_for<task<void>, task_dummy>);
static_assert(is_placeholder_for<task<int>, task_dummy>);

}

} // namespace shion
