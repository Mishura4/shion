#pragma once

#include "coro/coro_common.hpp"
#include "coro/detail/_simple_promise.hpp"
#include "coro/detail/_async_promise.hpp"
#include "coro/detail/_shared_promise.hpp"
#include "coro/promise.hpp"
#include "coro/awaitable.hpp"
#include "coro/enumerator.hpp"
#include "coro/concurrent_flush.hpp"
#include "coro/async.hpp"
#include "coro/job.hpp"

namespace shion::coro
{


SHION_EXPORT template <typename Reference = void, typename Value = void>
class task;

template <typename Reference = void, typename Value = void>
struct task_promise : public async_coro_promise<Reference, Value>
{
	using awaitable = task<Reference, Value>;

	static auto initial_suspend() -> std::suspend_never { return {}; }
};


template <typename Reference, typename Value>
class task : public basic_coroutine<Reference, task_promise<Reference, Value>>
{
	using base = basic_coroutine<Reference, task_promise<Reference, Value>>;

public:
	using base::base;
	using base::operator=;
};


}

/*
#include "coro/task.hpp"
#include "coro/coroutine.hpp"
#include "coro/when_any.hpp"
#include "coro/state_machine.hpp"
#include "coro/event_hook.hpp"
*/
