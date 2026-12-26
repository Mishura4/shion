#pragma once

#include "coro/coro.hpp"
#include "coro/detail/_simple_promise.hpp"
#include "coro/awaitable.hpp"
#include "coro/enumerator.hpp"
#include "coro/concurrent_flush.hpp"
#include "coro/detail/_async_promise.hpp"
#include "coro/async.hpp"
#include "coro/job.hpp"

namespace shion::coro
{

template <typename Ref, typename Value>
class co_awaitable : public basic_coroutine<Ref, basic_coro_promise<detail::coro::simple_continuation_controller, Ref, Value>>
{
private:
	using base = basic_coroutine<Ref, basic_coro_promise<detail::coro::simple_continuation_controller, Ref, Value>>;
	
public:
	using base::base;
	using base::operator=;
};

template <typename Value, template <typename> typename StateHolder = std::shared_ptr>
class async_promise : private basic_promise<detail::coro::shared_continuation_controller<>, Value, void, StateHolder>
{
};

static_assert(std::same_as<co_awaitable<int>::reference, int&>);

}
/*
#include "coro/coroutine.hpp"
#include "coro/task.hpp"
#include "coro/when_any.hpp"
#include "coro/state_machine.hpp"
#include "coro/event_hook.hpp"
*/
