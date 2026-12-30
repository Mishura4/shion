#pragma once

#include <shion/common/defines.hpp>

#if !SHION_BUILDING_MODULES
#include "coro.hpp"
#include "awaitable.hpp"

#include <utility>
#include <type_traits>
#include <functional>
#include <atomic>
#include <cstddef>
#endif

namespace SHION_NAMESPACE
{

namespace coro
{

SHION_EXPORT struct async_dummy
{
	int* dummy_shared_state = nullptr;
};

/**
 * @class async async.h coro/async.h
 * @brief A co_await-able object handling an async operation in conjunction with the caller.
 *
 * This type can be used as a coroutine or as a wrapper for an asynchronous function. In both cases the operation will start immediately and can be awaited later to retrive the result.
 */
template <typename Reference, typename Value>
class async : public detail::coro::basic_async<Reference, async_coro_promise<Reference, Value>>
{
	using base = detail::coro::basic_async<Reference, async_coro_promise<Reference, Value>>;

public:
	using base::base;
	using typename base::promise_type;

	async() = default;
	async(const async&) = delete;
	async(async&&) = default;
	~async() = default;

	auto operator=(const async&) -> async& = delete;
	auto operator=(async&&) -> async& = default;
};

static_assert(is_placeholder_for<async<>, async_dummy>);
static_assert(std::movable<async<int>>);
static_assert(!std::copyable<async<int>>);

static_assert(is_placeholder_for<async<>, coro::async_dummy>);

}

} // namespace shion
