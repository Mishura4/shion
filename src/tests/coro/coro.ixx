module;

#include <shion/common/defines.hpp>

#if !SHION_IMPORT_STD
#include <future>
#endif

export module shion.tests:coro;

import shion;

import :suite;

#if SHION_IMPORT_STD
import std;
#endif

namespace shion::tests
{

class co_barrier : public async<void>
{
	std::unique_ptr<std::promise<void>> _promise;

	static auto _build() -> co_barrier
	{
		auto p = std::make_unique<std::promise<void>>();
		auto promise = p.get();
		return co_barrier{
			async([promise](std::invocable<> auto callback) -> void {
				auto thread = std::thread([cb = std::move(callback), f = promise->get_future()]() mutable {
					f.wait();
					cb();
				});
				thread.detach();
			}),
			std::move(p)
		};
	}

	co_barrier(async<void> a, std::unique_ptr<std::promise<void>> p) :
		async(std::move(a)),
		_promise(std::move(p))
	{
		
	}

public:
	co_barrier() : co_barrier(_build())
	{
	}

	void operator()()
	{
		_promise->set_value();
	}
};

bool promise_value(test& t);
bool promise_await(test& t);
bool promise_lifetime(test& t);
auto promise_cancel(test& t) -> async<bool>;
	
bool state_machine_generator(test& t);
bool state_machine_coroutine(test& t);
bool state_machine_continuation(test& t);

bool enumerator_finite(test& t);
bool enumerator_infinite(test& t);
bool enumerator_exceptions(test& t);
bool enumerator_destructions(test& t);
bool enumerator_references(test& t);

bool event_hook_simple(test& t) { t.skip(); return true; }
bool event_hook_order(test& t) { t.skip(); return true; }
bool event_hook_stress_push(test& t) { t.skip(); return true; }

auto task_completed(test &t) -> async<bool>;
auto task_await(test &t) -> async<bool>;
auto task_is_eager(test &t) -> async<bool>;
auto task_lifetime(test &t) -> async<bool>;
auto task_reawait(test &t) -> async<bool>;
auto task_awaitqueue(test &t) -> async<bool>;
auto task_race(test &t) -> async<bool>;
auto task_abandon(test &t) -> async<bool>;

auto shared_task_copy(test &t) -> async<bool>;
auto shared_task_refcount(test &t) -> async<bool>;

}
