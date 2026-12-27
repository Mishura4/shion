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

namespace coro
{

/**
 * @class task task.h coro/task.h
 * @brief A coroutine task. It starts immediately on construction and can be co_await-ed by multiple clients, making it perfect for parallel coroutines returning a value.
 */
template <typename Reference, typename Value, typename Allocator>
class task : public basic_coroutine<Reference, detail::coro::task_promise<Reference, Value, Allocator>>
{
	using base = basic_coroutine<Reference, detail::coro::task_promise<Reference, Value, Allocator>>;

public:
	using base::base;
	using base::operator=;
};

}

namespace detail::coro
{

static_assert(is_placeholder_for<task<void>, task_dummy>);
static_assert(is_placeholder_for<task<int>, task_dummy>);

}

} // namespace shion
